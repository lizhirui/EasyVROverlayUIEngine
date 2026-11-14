#include "python_grid_binding.h"
#include "python_error.h"
#include "python_control_binding.h"
#include "python_control_trampoline.h"
#include "python_selection_trampoline.h"
#include "python_render_context.h"
#include <pybind11/stl.h>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

using namespace std;

namespace py = pybind11;

class python_grid_binding::trampoline : public python_selection_trampoline<easyvr::grid>
{
    protected:
        easyvr::grid_value_t read_cell_value(uint64_t row, uint64_t column) const override
        {
            py::gil_scoped_acquire lock;
            auto callback = py::get_override(static_cast<const easyvr::grid *>(this), "read_cell_value");
            return callback ? python_grid_binding::get_value(callback(row, column)) : easyvr::grid::read_cell_value(row, column);
        }

        bool write_cell_value(uint64_t row, uint64_t column, const easyvr::grid_value_t &value, u32string &error) override
        {
            py::gil_scoped_acquire lock;
            auto callback = py::get_override(static_cast<const easyvr::grid *>(this), "write_cell_value");
            return callback ? python_grid_binding::get_write_result(callback(row, column, py::cast(value)), error) : easyvr::grid::write_cell_value(row, column, value, error);
        }

        void render_cell(easyvr::render_context &context, const easyvr::grid_cell_render_t &cell) const override
        {
            py::gil_scoped_acquire lock;
            auto callback = py::get_override(static_cast<const easyvr::grid *>(this), "render_cell");

            if(callback)
            {
                python_grid_binding::invoke_renderer(callback, context, *this, cell);
            }
            else
            {
                easyvr::grid::render_cell(context, cell);
            }
        }

    public:
        explicit trampoline(const u32string &name) : python_selection_trampoline<easyvr::grid>(name)
        {
        }
};

easyvr::grid_value_t python_grid_binding::get_value(py::handle value)
{
    if(py::isinstance<py::bool_>(value))
    {
        return value.cast<bool>();
    }

    if(py::isinstance<py::str>(value))
    {
        return value.cast<u32string>();
    }

    if(py::isinstance<py::int_>(value))
    {
        return value.cast<int64_t>();
    }

    if(py::isinstance<py::float_>(value))
    {
        double number = value.cast<double>();

        if(!isfinite(number))
        {
            python_error::raise_error(py::handle(PyExc_ValueError), "grid_finite_number_required");
        }

        return number;
    }

    python_error::raise_error(py::handle(PyExc_TypeError), "grid_value_type_required");
}

bool python_grid_binding::get_write_result(py::handle value, u32string &error)
{
    if(value.is_none())
    {
        return true;
    }

    if(py::isinstance<py::str>(value))
    {
        error = value.cast<u32string>();
        return false;
    }

    if(py::isinstance<py::tuple>(value))
    {
        auto pair = value.cast<py::tuple>();

        if(pair.size() != 2u)
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "grid_write_result_invalid");
        }

        error = pair[1u].cast<u32string>();
        return pair[0u].cast<bool>();
    }

    if(!py::isinstance<py::bool_>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "grid_write_result_invalid");
    }

    return value.cast<bool>();
}

shared_ptr<PyObject> python_grid_binding::retain_object(py::handle value)
{
    Py_INCREF(value.ptr());

    return shared_ptr<PyObject>(value.ptr(), [](PyObject *object)
    {
        if(Py_IsInitialized())
        {
            py::gil_scoped_acquire lock;
            Py_DECREF(object);
        }
    });
}

void python_grid_binding::invoke_renderer(py::handle callback, easyvr::render_context &context, const easyvr::grid &owner, const easyvr::grid_cell_render_t &cell)
{
    auto view = make_shared<python_render_context>(context, owner);

    try
    {
        py::reinterpret_borrow<py::object>(callback)(view, cell);
        view->close_context();
    }
    catch(...)
    {
        view->close_context();
        throw;
    }
}

void python_grid_binding::bind_type_list(py::module_ &module)
{
    py::class_<easyvr::grid_column_t>(module, "grid_column")

    .def(py::init([](const u32string &text, uint64_t width, bool editable)
    {
        return easyvr::grid_column_t{text, width, editable};
    }),
    py::arg("text") = U"", py::arg("width") = easyvr::grid_column_t::DEFAULT_WIDTH, py::arg("editable") = true)
    .def_readwrite("text", &easyvr::grid_column_t::text)
    .def_readwrite("width", &easyvr::grid_column_t::width)
    .def_readwrite("editable", &easyvr::grid_column_t::editable);
    py::class_<easyvr::grid_cell_t>(module, "grid_cell")

    .def(py::init([](uint64_t row, uint64_t column)
    {
        return easyvr::grid_cell_t{row, column};
    }),
    py::arg("row") = 0u, py::arg("column") = 0u)
    .def_readwrite("row", &easyvr::grid_cell_t::row)
    .def_readwrite("column", &easyvr::grid_cell_t::column);
    py::enum_<easyvr::grid_selection_mode_t>(module, "grid_selection_mode")
    .value("cell", easyvr::grid_selection_mode_t::cell)
    .value("row", easyvr::grid_selection_mode_t::row);
    py::class_<easyvr::grid_cell_render_t>(module, "grid_cell_render")
    .def_readonly("cell", &easyvr::grid_cell_render_t::cell)

    .def_property_readonly("rectangle", [](const easyvr::grid_cell_render_t &cell)
    {
        return py::make_tuple(cell.rectangle.left, cell.rectangle.top, cell.rectangle.width, cell.rectangle.height);
    })

    .def_readonly("value", &easyvr::grid_cell_render_t::value)
    .def_readonly("selected", &easyvr::grid_cell_render_t::selected)
    .def_readonly("hovered", &easyvr::grid_cell_render_t::hovered)
    .def_readonly("editing", &easyvr::grid_cell_render_t::editing);
    using native_type = easyvr::grid;
    py::class_<native_type, easyvr::selection_control, trampoline, py::smart_holder> type(module, "grid", py::dynamic_attr());
    type.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_column_list_changed", &native_type::on_column_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_column_width_changed", &native_type::on_column_width_changed);
    python_control_binding::bind_event<native_type>(type, "on_column_click", &native_type::on_column_click);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_cell_double_click", &native_type::on_cell_double_click);
    python_control_binding::bind_event<native_type>(type, "on_cell_value_changed", &native_type::on_cell_value_changed);
    python_control_binding::bind_event<native_type>(type, "on_scroll_offset_changed", &native_type::on_scroll_offset_changed);
    python_control_binding::bind_event<native_type>(type, "on_horizontal_scroll_offset_changed", &native_type::on_horizontal_scroll_offset_changed);
    python_control_binding::bind_event<native_type>(type, "on_row_height_changed", &native_type::on_row_height_changed);
    python_control_binding::bind_event<native_type>(type, "on_header_height_changed", &native_type::on_header_height_changed);
    python_control_binding::bind_event<native_type>(type, "on_edit_started", &native_type::on_edit_started);
    python_control_binding::bind_event<native_type>(type, "on_edit_committed", &native_type::on_edit_committed);
    python_control_binding::bind_event<native_type>(type, "on_edit_cancelled", &native_type::on_edit_cancelled);
    python_control_binding::bind_event<native_type>(type, "on_edit_failed", &native_type::on_edit_failed);
    type.def_property("column_list", &native_type::get_column_list, &native_type::set_column_list);
    type.def_property("row_count", &native_type::get_row_count, &native_type::set_row_count);
    type.def_property("edit_text", &native_type::get_edit_text, &native_type::set_edit_text);
    type.def_property_readonly("editing", &native_type::get_editing);
    type.def_property_readonly("edit_cell", &native_type::get_edit_cell);
    type.def_property_readonly("edit_error", &native_type::get_edit_error);
    type.def_property_readonly("selected_cell_list", &native_type::get_selected_cell_list);
    type.def("get_column_list", &native_type::get_column_list);
    type.def("set_column_list", &native_type::set_column_list);
    type.def("get_row_count", &native_type::get_row_count);
    type.def("set_row_count", &native_type::set_row_count);
    type.def("get_cell_value", &native_type::get_cell_value);

    type.def("set_cell_value", [](native_type &self, uint64_t row, uint64_t column, py::handle value)
    {
        self.set_cell_value(row, column, get_value(value));
    });

    type.def_static("get_value_text", [](py::handle value)
    {
        return native_type::get_value_text(get_value(value));
    });

    type.def("select_cell", &native_type::select_cell, py::arg("row"), py::arg("column"), py::arg("extend") = false, py::arg("toggle") = false);
    type.def("get_cell_selected", &native_type::get_cell_selected);
    type.def("get_cell_at", &native_type::get_cell_at);

    type.def("get_cell_rectangle", [](native_type &self, uint64_t row, uint64_t column)
    {
        auto rectangle = self.get_cell_rectangle(row, column);
        return py::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    });

    type.def("get_vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible);
    type.def("get_horizontal_scrollbar_visible", &native_type::get_horizontal_scrollbar_visible);
    type.def("get_visible_row_count", &native_type::get_visible_row_count);
    type.def("set_column_width", &native_type::set_column_width);
    type.def("begin_scrollbar_drag", &native_type::begin_scrollbar_drag);
    type.def("update_scrollbar_drag", &native_type::update_scrollbar_drag);
    type.def("end_scrollbar_drag", &native_type::end_scrollbar_drag);
    type.def("begin_edit", &native_type::begin_edit);
    type.def("commit_edit", py::overload_cast<>(&native_type::commit_edit));

    type.def("commit_edit", [](native_type &self, py::handle value)
    {
        return self.commit_edit(get_value(value));
    });

    type.def("cancel_edit", &native_type::cancel_edit);
    type.def("refresh_data", &native_type::refresh_data);

    type.def("set_data_provider", [](native_type &self, uint64_t count, py::object reader, py::object writer)
    {
        if((PyCallable_Check(reader.ptr()) == 0) || (!writer.is_none() && (PyCallable_Check(writer.ptr()) == 0)))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "callable_required", {"reader/writer"});
        }

        auto read = retain_object(reader);
        native_type::value_writer_t write;

        if(!writer.is_none())
        {
            auto retained = retain_object(writer);

            write = [retained](uint64_t row, uint64_t column, const easyvr::grid_value_t &value, u32string &error)
            {
                py::gil_scoped_acquire lock;
                return get_write_result(py::reinterpret_borrow<py::object>(retained.get())(row, column, py::cast(value)), error);
            };
        }

        self.set_data_provider(count, [read](uint64_t row, uint64_t column)
        {
            py::gil_scoped_acquire lock;
            return get_value(py::reinterpret_borrow<py::object>(read.get())(row, column));
        },
        move(write));
    },
    py::arg("row_count"), py::arg("reader"), py::arg("writer") = py::none());

    type.def("set_cell_renderer", [](native_type &self, py::object callback)
    {
        if(callback.is_none())
        {
            self.set_cell_renderer({});
            return;
        }

        if(PyCallable_Check(callback.ptr()) == 0)
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "callable_required", {"renderer"});
        }

        auto retained = retain_object(callback);

        self.set_cell_renderer([retained, &self](easyvr::render_context &context, const easyvr::grid_cell_render_t &cell)
        {
            py::gil_scoped_acquire lock;
            invoke_renderer(py::handle(retained.get()), context, self, cell);
        });
    },
    py::arg("renderer"));

    type.def("set_edit_validator", [](native_type &self, py::object callback)
    {
        if(callback.is_none())
        {
            self.set_edit_validator({});
            return;
        }

        if(PyCallable_Check(callback.ptr()) == 0)
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "callable_required", {"validator"});
        }

        auto retained = retain_object(callback);

        self.set_edit_validator([retained](easyvr::grid_cell_t cell, const easyvr::grid_value_t &value, u32string &error)
        {
            py::gil_scoped_acquire lock;
            return get_write_result(py::reinterpret_borrow<py::object>(retained.get())(cell, py::cast(value)), error);
        });
    },
    py::arg("validator"));
}