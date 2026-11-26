#include "python_grid_binding.h"
#include "python_error.h"
#include "python_control_binding.h"
#include "python_grid_trampoline.h"
#include "python_grid_hook.h"
#include "python_render_context.h"
#include <pybind11/stl.h>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>

using namespace std;

namespace py = pybind11;

class python_grid_binding::callback_slot
{
    private:
        static constexpr char CALLBACK_MAP_ATTRIBUTE[] = "_grid_callback_map";
        shared_ptr<PyObject> wrapper;
        shared_ptr<PyObject> key;

        py::object get_callback_map() const
        {
            auto owner = py::reinterpret_borrow<py::object>(wrapper.get())();
            return owner.is_none() ? py::none() : py::getattr(owner, CALLBACK_MAP_ATTRIBUTE, py::none());
        }

    public:
        callback_slot(py::handle owner, py::handle handler) : wrapper(retain_object(py::weakref(owner))), key(retain_object(py::int_(reinterpret_cast<uintptr_t>(this))))
        {
            auto map = get_callback_map();

            if(map.is_none())
            {
                map = py::dict();
                py::setattr(owner, CALLBACK_MAP_ATTRIBUTE, map);
            }

            map[py::handle(key.get())] = handler;
        }

        ~callback_slot()
        {
            if(Py_IsInitialized())
            {
                py::gil_scoped_acquire lock;

                try
                {
                    auto map = get_callback_map();

                    if(!map.is_none())
                    {
                        map.attr("pop")(py::handle(key.get()), py::none());
                    }
                }
                catch(const py::error_already_set &)
                {
                }
            }
        }

        py::object get_handler() const
        {
            auto map = get_callback_map();
            return map.is_none() ? py::none() : map.attr("get")(py::handle(key.get()));
        }
};

python_grid_hook &python_grid_binding::get_hook(easyvrui::grid &self)
{
    auto hook = dynamic_cast<python_grid_hook *>(&self);

    if(hook == nullptr)
    {
        python_error::raise_error(py::handle(PyExc_RuntimeError), "operation_failed", {"Python Grid hook is unavailable"});
    }

    return *hook;
}

easyvrui::grid_value_t python_grid_binding::get_value(py::handle value)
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

        if((pair.size() != 2u) || (!py::isinstance<py::bool_>(pair[0u]) || !py::isinstance<py::str>(pair[1u])))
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

void python_grid_binding::invoke_renderer(py::handle callback, easyvrui::render_context &context, const easyvrui::grid &owner, const easyvrui::grid_cell_render_t &cell)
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

uint64_t python_grid_binding::get_column_width(py::handle value)
{
    if(!py::isinstance<py::int_>(value) || py::isinstance<py::bool_>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "grid_integer_required");
    }

    uint64_t width = static_cast<uint64_t>(PyLong_AsUnsignedLongLong(value.ptr()));

    if(PyErr_Occurred())
    {
        throw py::error_already_set();
    }

    if((width == 0u) || (width > static_cast<uint64_t>(numeric_limits<int64_t>::max())))
    {
        python_error::raise_error(py::handle(PyExc_ValueError), "positive_rect_required");
    }

    return width;
}

void python_grid_binding::bind_type_list(py::module_ &module)
{
    py::class_<easyvrui::grid_column_t>(module, "grid_column")

    .def(py::init([](const u32string &text, py::handle width, bool editable)
    {
        return easyvrui::grid_column_t{text, get_column_width(width), editable};
    }),
    py::arg("text") = U"", py::arg("width") = easyvrui::grid_column_t::DEFAULT_WIDTH, py::arg("editable") = true)
    .def_readwrite("text", &easyvrui::grid_column_t::text)
    .def_readwrite("width", &easyvrui::grid_column_t::width)
    .def_readwrite("editable", &easyvrui::grid_column_t::editable);
    py::class_<easyvrui::grid_cell_t>(module, "grid_cell")

    .def(py::init([](uint64_t row, uint64_t column)
    {
        return easyvrui::grid_cell_t{row, column};
    }),
    py::arg("row") = 0u, py::arg("column") = 0u)
    .def_readwrite("row", &easyvrui::grid_cell_t::row)
    .def_readwrite("column", &easyvrui::grid_cell_t::column)

    .def("__eq__", [](const easyvrui::grid_cell_t &left, const easyvrui::grid_cell_t &right)
    {
        return left == right;
    },
    py::is_operator());
    py::enum_<easyvrui::grid_selection_mode_t>(module, "grid_selection_mode")
    .value("cell", easyvrui::grid_selection_mode_t::cell)
    .value("row", easyvrui::grid_selection_mode_t::row);
    py::class_<easyvrui::render_rectangle_t>(module, "render_rectangle")
    .def(py::init<>())
    .def(py::init<double, double, double, double>(), py::arg("left"), py::arg("top"), py::arg("width"), py::arg("height"))
    .def_readwrite("left", &easyvrui::render_rectangle_t::left)
    .def_readwrite("top", &easyvrui::render_rectangle_t::top)
    .def_readwrite("width", &easyvrui::render_rectangle_t::width)
    .def_readwrite("height", &easyvrui::render_rectangle_t::height)

    .def("__iter__", [](const easyvrui::render_rectangle_t &rectangle)
    {
        return py::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height).attr("__iter__")();
    });

    py::class_<easyvrui::grid_cell_render_t>(module, "grid_cell_render")

    .def(py::init([](easyvrui::grid_cell_t cell, easyvrui::render_rectangle_t rectangle, py::handle value, bool selected, bool hovered, bool editing)
    {
        return easyvrui::grid_cell_render_t{cell, rectangle, get_value(value), selected, hovered, editing};
    }),
    py::arg("cell") = easyvrui::grid_cell_t{}, py::arg("rectangle") = easyvrui::render_rectangle_t{}, py::arg("value") = U"", py::arg("selected") = false, py::arg("hovered") = false, py::arg("editing") = false)
    .def_readwrite("cell", &easyvrui::grid_cell_render_t::cell)
    .def_readwrite("rectangle", &easyvrui::grid_cell_render_t::rectangle)

    .def_property("value", [](const easyvrui::grid_cell_render_t &item)
    {
        return py::cast(item.value);
    },

    [](easyvrui::grid_cell_render_t &item, py::handle value)
    {
        item.value = get_value(value);
    })

    .def_readwrite("selected", &easyvrui::grid_cell_render_t::selected)
    .def_readwrite("hovered", &easyvrui::grid_cell_render_t::hovered)
    .def_readwrite("editing", &easyvrui::grid_cell_render_t::editing);
    using native_type = easyvrui::grid;
    py::class_<native_type, easyvrui::selection_control, python_grid_trampoline<native_type>, py::smart_holder> type(module, "grid", py::dynamic_attr());
    type.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_selection_control_protected<native_type, python_grid_trampoline<native_type>>(type);
    python_control_binding::bind_base_method<native_type, python_grid_trampoline<native_type>>(type, "notify_selection_changed", &python_grid_trampoline<native_type>::call_base_notify_selection_changed, py::arg("previous"), py::arg("previous_index"));
    python_control_binding::bind_base_method<native_type, python_grid_trampoline<native_type>>(type, "set_horizontal_scrollbar_enabled", &python_grid_trampoline<native_type>::call_base_set_horizontal_scrollbar_enabled, py::arg("value"));
    python_control_binding::bind_base_method<native_type, python_grid_trampoline<native_type>>(type, "remap_row_selection", &python_grid_trampoline<native_type>::call_base_remap_row_selection, py::arg("row_count"), py::arg("mapper"));
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "selection_mode", &native_type::get_selection_mode, &native_type::set_selection_mode);
    python_control_binding::bind_attribute<native_type>(type, "multi_select", &native_type::get_multi_select, &native_type::set_multi_select);
    python_control_binding::bind_attribute<native_type>(type, "row_height", &native_type::get_row_height, &native_type::set_row_height);
    python_control_binding::bind_attribute<native_type>(type, "header_height", &native_type::get_header_height, &native_type::set_header_height);
    python_control_binding::bind_attribute<native_type>(type, "read_only", &native_type::get_read_only, &native_type::set_read_only);
    python_control_binding::bind_attribute<native_type>(type, "selected_index", &native_type::get_selected_index, &native_type::set_selected_index);
    python_control_binding::bind_event<native_type>(type, "on_column_list_changed", &native_type::on_column_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_column_width_changed", &native_type::on_column_width_changed);
    python_control_binding::bind_event<native_type>(type, "on_column_click", &native_type::on_column_click);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_cell_double_click", &native_type::on_cell_double_click);
    python_control_binding::bind_event<native_type>(type, "on_cell_value_changed", &native_type::on_cell_value_changed);
    python_control_binding::bind_event<native_type>(type, "on_row_height_changed", &native_type::on_row_height_changed);
    python_control_binding::bind_event<native_type>(type, "on_header_height_changed", &native_type::on_header_height_changed);
    python_control_binding::bind_event<native_type>(type, "on_edit_started", &native_type::on_edit_started);
    python_control_binding::bind_event<native_type>(type, "on_edit_committed", &native_type::on_edit_committed);
    python_control_binding::bind_event<native_type>(type, "on_edit_cancelled", &native_type::on_edit_cancelled);
    python_control_binding::bind_event<native_type>(type, "on_edit_failed", &native_type::on_edit_failed);

    type.def_property("column_list", [](const native_type &self)
    {
        return self.get_column_list();
    },
    &native_type::set_column_list);
    python_control_binding::bind_attribute<native_type>(type, "row_count", &native_type::get_row_count, &native_type::set_row_count);
    python_control_binding::bind_attribute<native_type>(type, "edit_text", &native_type::get_edit_text, &native_type::set_edit_text);
    python_control_binding::bind_attribute<native_type>(type, "editing", &native_type::get_editing, nullptr);
    python_control_binding::bind_attribute<native_type>(type, "edit_cell", &native_type::get_edit_cell, nullptr);
    python_control_binding::bind_attribute<native_type>(type, "edit_error", &native_type::get_edit_error, nullptr);
    python_control_binding::bind_attribute<native_type>(type, "selected_cell_list", &native_type::get_selected_cell_list, nullptr);

    type.def("__getitem__", [](const native_type &self, pair<uint64_t, uint64_t> cell)
    {
        return self.get_cell_value(cell.first, cell.second);
    });

    type.def("__setitem__", [](native_type &self, pair<uint64_t, uint64_t> cell, py::handle value)
    {
        self.set_cell_value(cell.first, cell.second, get_value(value));
    });

    type.def_static("get_value_text", [](py::handle value)
    {
        return native_type::get_value_text(get_value(value));
    });

    type.def("select_cell", &native_type::select_cell, py::arg("row"), py::arg("column"), py::arg("extend") = false, py::arg("toggle") = false);
    type.def("is_cell_selected", &native_type::get_cell_selected, py::arg("row"), py::arg("column"));
    type.def("get_cell_at", &native_type::get_cell_at);

    type.def("get_cell_rectangle", [](native_type &self, uint64_t row, uint64_t column)
    {
        return self.get_cell_rectangle(row, column);
    });

    type.def_property_readonly("vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible);
    type.def_property_readonly("horizontal_scrollbar_visible", &native_type::get_horizontal_scrollbar_visible);
    type.def_property_readonly("visible_row_count", &native_type::get_visible_row_count);

    type.def("set_column_width", [](native_type &self, uint64_t column, py::handle width)
    {
        self.set_column_width(column, get_column_width(width));
    });

    type.def("begin_edit", &native_type::begin_edit);
    type.def("commit_edit", py::overload_cast<>(&native_type::commit_edit));

    type.def("commit_edit", [](native_type &self, py::handle value)
    {
        return self.commit_edit(get_value(value));
    });

    type.def("cancel_edit", &native_type::cancel_edit);
    type.def("refresh_data", &native_type::refresh_data);

    type.def("read_cell_value", [](native_type &self, uint64_t row, uint64_t column)
    {
        return get_hook(self).read_cell_value_base(row, column);
    });

    type.def("write_cell_value", [](native_type &self, uint64_t row, uint64_t column, py::handle value)
    {
        std::u32string error;
        bool accepted = get_hook(self).write_cell_value_base(row, column, get_value(value), error);
        return py::make_tuple(accepted, error);
    });

    type.def("get_cell_value_choice_list", [](native_type &self, uint64_t row, uint64_t column) -> py::object
    {
        auto value = get_hook(self).get_cell_value_choice_list_base(row, column);
        return value ? py::cast(*value) : py::none();
    });

    type.def("get_row_icon", [](native_type &self, uint64_t row)
    {
        return std::const_pointer_cast<drawing_image>(get_hook(self).get_row_icon_base(row));
    });

    type.def("render_cell", [](native_type &self, python_render_context &context, const easyvrui::grid_cell_render_t &cell)
    {
        get_hook(self).render_cell_base(context, cell);
    });

    type.def("set_data_provider", [](py::object owner, uint64_t count, py::object reader, py::object writer)
    {
        if((PyCallable_Check(reader.ptr()) == 0) || (!writer.is_none() && (PyCallable_Check(writer.ptr()) == 0)))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "callable_required", {"reader/writer"});
        }

        auto read = make_shared<callback_slot>(owner, reader);
        native_type::value_writer_t write;

        if(!writer.is_none())
        {
            auto retained = make_shared<callback_slot>(owner, writer);

            write = [retained](uint64_t row, uint64_t column, const easyvrui::grid_value_t &value, u32string &error)
            {
                py::gil_scoped_acquire lock;
                auto handler = retained->get_handler();
                return !handler.is_none() && get_write_result(handler(row, column, py::cast(value)), error);
            };
        }

        owner.cast<native_type &>().set_data_provider(count, [read](uint64_t row, uint64_t column)
        {
            py::gil_scoped_acquire lock;
            auto handler = read->get_handler();
            return handler.is_none() ? easyvrui::grid_value_t{u32string{}} : get_value(handler(row, column));
        },
        move(write));
    },
    py::arg("row_count"), py::arg("reader"), py::arg("writer") = py::none());

    type.def("set_cell_renderer", [](py::object owner, py::object callback)
    {
        auto &self = owner.cast<native_type &>();

        if(callback.is_none())
        {
            self.set_cell_renderer({});
            return;
        }

        if(PyCallable_Check(callback.ptr()) == 0)
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "callable_required", {"renderer"});
        }

        auto retained = make_shared<callback_slot>(owner, callback);

        self.set_cell_renderer([retained, &self](easyvrui::render_context &context, const easyvrui::grid_cell_render_t &cell)
        {
            py::gil_scoped_acquire lock;
            auto handler = retained->get_handler();

            if(!handler.is_none())
            {
                invoke_renderer(handler, context, self, cell);
            }
        });
    },
    py::arg("renderer"));

    type.def("set_edit_validator", [](py::object owner, py::object callback)
    {
        auto &self = owner.cast<native_type &>();

        if(callback.is_none())
        {
            self.set_edit_validator({});
            return;
        }

        if(PyCallable_Check(callback.ptr()) == 0)
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "callable_required", {"validator"});
        }

        auto retained = make_shared<callback_slot>(owner, callback);

        self.set_edit_validator([retained](easyvrui::grid_cell_t cell, const easyvrui::grid_value_t &value, u32string &error)
        {
            py::gil_scoped_acquire lock;
            auto handler = retained->get_handler();
            return handler.is_none() || get_write_result(handler(cell, py::cast(value)), error);
        });
    },
    py::arg("validator"));
}