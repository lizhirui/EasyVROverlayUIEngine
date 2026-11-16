#include "python_diagnostic_binding.h"
#include "python_error.h"
#include "easyvrui/common/error.h"
#include "easyvrui/localization/error.h"
#include "easyvrui/localization/language_pack.h"
#include "easyvrui/localization/request_error.h"
#include "easyvrui/render/render_style.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace py = pybind11;
using namespace std;

easyvrui::error_diagnostic python_diagnostic_binding::get_diagnostic_value(py::handle value)
{
    if(py::isinstance<easyvrui::error_diagnostic>(value))
    {
        return value.cast<easyvrui::error_diagnostic>();
    }

    if(py::hasattr(value, KEY_DIAGNOSTIC))
    {
        return value.attr(KEY_DIAGNOSTIC).cast<easyvrui::error_diagnostic>();
    }

    if((((py::hasattr(value, "file") && py::hasattr(value, "line")) && py::hasattr(value, "column")) && py::hasattr(value, "function")) && py::hasattr(value, "condition"))
    {
        return easyvrui::error_diagnostic(value.attr("file").cast<string>(), value.attr("line").cast<uint64_t>(), value.attr("column").cast<uint64_t>(), value.attr("function").cast<string>(), value.attr("condition").cast<string>());
    }

    return python_error::get_caller_diagnostic();
}

easyvrui::error_diagnostic python_diagnostic_binding::get_location(py::handle value, const string &condition)
{
    if(!value.is_none() && !py::isinstance<easyvrui::error_diagnostic>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "property_type_mismatch", {"location"});
    }

    auto origin = value.is_none() ? python_error::get_caller_diagnostic() : get_diagnostic_value(value);
    return easyvrui::error_diagnostic(origin.get_file(), origin.get_line(), origin.get_column(), origin.get_function(), condition);
}

py::object python_diagnostic_binding::get_exception_class(exception_type_t type)
{
    auto module = py::module_::import(MODULE_NAME);

    switch(type)
    {
        case exception_type_t::engine:
        {
            return module.attr("engine_error");
        }

        case exception_type_t::request:
        {
            return module.attr("request_error");
        }

        case exception_type_t::invalid_argument:
        {
            return module.attr("localized_invalid_argument");
        }

        case exception_type_t::runtime:
        {
            return module.attr("localized_runtime_error");
        }
    }

    easyvrui::fail(easyvrui::error_key_t::operation_failed);
}

bool python_diagnostic_binding::is_error_type(py::handle type)
{
    return PyExceptionClass_Check(type.ptr()) && py::hasattr(type, KEY_TYPE);
}

py::object python_diagnostic_binding::get_semantic_key(py::handle python_type, const string &key)
{
    auto type = static_cast<exception_type_t>(python_type.attr(KEY_TYPE).cast<uint32_t>());

    if(type == exception_type_t::request)
    {
        return py::str(key);
    }

    auto module = py::module_::import(MODULE_NAME);
    auto enumeration = (type == exception_type_t::engine) ? module.attr("error_key") : module.attr("language_key");
    return py::getattr(enumeration, key.c_str(), enumeration.attr("unknown"));
}

void python_diagnostic_binding::initialize_error(py::handle value, const string &message, const easyvrui::error_diagnostic &diagnostic, const string &key, const vector<string> &argument_list, py::handle native_key)
{
    value.attr("args") = py::make_tuple(message);
    value.attr(KEY_DIAGNOSTIC) = py::cast(easyvrui::error_diagnostic(diagnostic));
    value.attr(KEY_LANGUAGE) = py::str(key);
    value.attr(KEY_ARGUMENT_LIST) = py::cast(argument_list);
    value.attr(KEY_NATIVE_KEY) = native_key;
}

py::object python_diagnostic_binding::create_error(py::handle type, const string &message, const easyvrui::error_diagnostic &diagnostic, const string &key, const vector<string> &argument_list)
{
    auto *base = reinterpret_cast<PyTypeObject *>(PyExc_BaseException);
    py::tuple empty(0u);
    auto *created = base->tp_new(reinterpret_cast<PyTypeObject *>(type.ptr()), empty.ptr(), nullptr);

    if(created == nullptr)
    {
        throw py::error_already_set();
    }

    auto result = py::reinterpret_steal<py::object>(created);
    initialize_error(result, message, diagnostic, key, argument_list, get_semantic_key(type, key));
    return result;
}

void python_diagnostic_binding::bind_exception_interface(py::handle python_type, exception_type_t type)
{
    python_type.attr(KEY_TYPE) = py::int_(static_cast<uint32_t>(type));

    python_type.attr("get_file") = py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_file();
    },
    py::name("get_file"), py::is_method(python_type));

    python_type.attr("get_line") = py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_line();
    },
    py::name("get_line"), py::is_method(python_type));

    python_type.attr("get_column") = py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_column();
    },
    py::name("get_column"), py::is_method(python_type));

    python_type.attr("get_function") = py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_function();
    },
    py::name("get_function"), py::is_method(python_type));

    python_type.attr("get_condition") = py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_condition();
    },
    py::name("get_condition"), py::is_method(python_type));

    python_type.attr("get_argument_list") = py::cpp_function([](py::object self)
    {
        return self.attr(KEY_ARGUMENT_LIST).cast<vector<string>>();
    },
    py::name("get_argument_list"), py::is_method(python_type));

    python_type.attr("get_message") = py::cpp_function([](py::object self, const string &key, const string &detail)
    {
        return get_diagnostic_value(self).get_message(key, detail);
    },
    py::name("get_message"), py::is_method(python_type), py::arg("key") = "", py::arg("detail") = "");
    auto property = py::reinterpret_borrow<py::object>(reinterpret_cast<PyObject *>(&PyProperty_Type));

    python_type.attr("file") = property(py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_file();
    }));

    python_type.attr("line") = property(py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_line();
    }));

    python_type.attr("column") = property(py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_column();
    }));

    python_type.attr("function") = property(py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_function();
    }));

    python_type.attr("condition") = property(py::cpp_function([](py::object self)
    {
        return get_diagnostic_value(self).get_condition();
    }));

    python_type.attr("language_key") = property(py::cpp_function([](py::object self)
    {
        return self.attr(KEY_LANGUAGE);
    }));

    python_type.attr("argument_list") = property(py::cpp_function([](py::object self)
    {
        return self.attr(KEY_ARGUMENT_LIST).cast<vector<string>>();
    }));
}

void python_diagnostic_binding::bind_diagnostic_type(py::module_ &module)
{
    py::class_<easyvrui::error_diagnostic>(module, "error_diagnostic")

    .def(py::init([](py::object location, const string &condition)
    {
        return get_location(location, condition);
    }),
    py::arg("location") = py::none(), py::arg("condition") = "")
    .def(py::init<string, uint64_t, uint64_t, string, string>(), py::arg("file"), py::arg("line"), py::arg("column"), py::arg("function"), py::arg("condition"))
    .def("get_file", &easyvrui::error_diagnostic::get_file)
    .def("get_line", &easyvrui::error_diagnostic::get_line)
    .def("get_column", &easyvrui::error_diagnostic::get_column)
    .def("get_function", &easyvrui::error_diagnostic::get_function)
    .def("get_condition", &easyvrui::error_diagnostic::get_condition)
    .def("get_message", &easyvrui::error_diagnostic::get_message, py::arg("key") = "", py::arg("detail") = "");

    module.def("get_error_diagnostic", [](py::object error)
    {
        if(!PyExceptionInstance_Check(error.ptr()))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "property_type_mismatch", {"error"});
        }

        return get_diagnostic_value(error);
    },
    py::arg("error"));

    module.def("get_error_message", [](py::object error)
    {
        if(!PyExceptionInstance_Check(error.ptr()))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "property_type_mismatch", {"error"});
        }

        if(py::hasattr(error, KEY_DIAGNOSTIC) || py::hasattr(error, "file"))
        {
            return py::str(error).cast<string>();
        }

        return python_error::get_caller_diagnostic().get_message({}, py::str(error).cast<string>());
    },
    py::arg("error"));
}

void python_diagnostic_binding::bind_exception_type(py::module_ &module)
{
    py::exception<easyvrui::engine_error> engine(module, "engine_error", PyExc_RuntimeError);
    py::exception<easyvrui::request_error> request(module, "request_error", PyExc_RuntimeError);
    py::exception<easyvrui::localized_invalid_argument> invalid(module, "localized_invalid_argument", PyExc_ValueError);
    py::exception<easyvrui::localized_runtime_error> runtime(module, "localized_runtime_error", PyExc_RuntimeError);
    bind_exception_interface(engine, exception_type_t::engine);
    bind_exception_interface(request, exception_type_t::request);
    bind_exception_interface(invalid, exception_type_t::invalid_argument);
    bind_exception_interface(runtime, exception_type_t::runtime);

    engine.attr("__init__") = py::cpp_function([](py::object self, easyvrui::error_key_t key, const vector<string> &argument_list, py::object location, const string &condition)
    {
        auto diagnostic = get_location(location, condition);
        string language_key(easyvrui::get_language_key(key));
        string message = diagnostic.get_message(language_key, easyvrui::language_pack::get_current().get_message(language_key, argument_list));
        initialize_error(self, message, diagnostic, language_key, argument_list, py::cast(key));
    },
    py::name("initialize_engine_error"), py::is_method(engine), py::arg("key"), py::arg("argument_list") = vector<string>{}, py::arg("location") = py::none(), py::arg("condition") = "");

    engine.attr("get_key") = py::cpp_function([](py::object self)
    {
        return self.attr(KEY_NATIVE_KEY).cast<easyvrui::error_key_t>();
    },
    py::name("get_key"), py::is_method(engine));

    request.attr("__init__") = py::cpp_function([](py::object self, const string &language_key, const string &message, const vector<string> &argument_list, py::object diagnostic)
    {
        auto origin = get_diagnostic_value(diagnostic);
        initialize_error(self, origin.get_message(language_key, message), origin, language_key, argument_list, py::str(language_key));
    },
    py::name("initialize_request_error"), py::is_method(request), py::arg("language_key"), py::arg("message"), py::arg("argument_list"), py::arg("diagnostic"));

    request.attr("get_language_key") = py::cpp_function([](py::object self)
    {
        return self.attr(KEY_LANGUAGE).cast<string>();
    },
    py::name("get_language_key"), py::is_method(request));

    invalid.attr("__init__") = py::cpp_function([](py::object self, easyvrui::language_key_t key, const vector<string> &argument_list, py::object location, const string &expression)
    {
        auto diagnostic = get_location(location, expression);
        string language_key(easyvrui::get_language_key(key));
        string message = diagnostic.get_message(language_key, easyvrui::get_localized_error(key, argument_list));
        initialize_error(self, message, diagnostic, language_key, argument_list, py::cast(key));
    },
    py::name("initialize_localized_invalid_argument"), py::is_method(invalid), py::arg("key"), py::arg("argument_list") = vector<string>{}, py::arg("location") = py::none(), py::arg("expression") = "");

    invalid.attr("get_language_key") = py::cpp_function([](py::object self)
    {
        return self.attr(KEY_NATIVE_KEY).cast<easyvrui::language_key_t>();
    },
    py::name("get_language_key"), py::is_method(invalid));

    runtime.attr("__init__") = py::cpp_function([](py::object self, easyvrui::language_key_t key, const vector<string> &argument_list, py::object location, const string &expression)
    {
        auto diagnostic = get_location(location, expression);
        string language_key(easyvrui::get_language_key(key));
        string message = diagnostic.get_message(language_key, easyvrui::get_localized_error(key, argument_list));
        initialize_error(self, message, diagnostic, language_key, argument_list, py::cast(key));
    },
    py::name("initialize_localized_runtime_error"), py::is_method(runtime), py::arg("key"), py::arg("argument_list") = vector<string>{}, py::arg("location") = py::none(), py::arg("expression") = "");

    runtime.attr("get_language_key") = py::cpp_function([](py::object self)
    {
        return self.attr(KEY_NATIVE_KEY).cast<easyvrui::language_key_t>();
    },
    py::name("get_language_key"), py::is_method(runtime));
}

void python_diagnostic_binding::bind_style_type(py::module_ &module)
{
    auto type = py::class_<easyvrui::render_style>(module, "render_style");
    type.def(py::init<>());
    type.def_static("get_disabled_color", &easyvrui::render_style::get_disabled_color, py::arg("color"));
    type.attr("CONTROL_BACKGROUND_COLOR") = easyvrui::render_style::CONTROL_BACKGROUND_COLOR;
    type.attr("TEXT_FOREGROUND_COLOR") = easyvrui::render_style::TEXT_FOREGROUND_COLOR;
    type.attr("SELECTED_TEXT_FOREGROUND_COLOR") = easyvrui::render_style::SELECTED_TEXT_FOREGROUND_COLOR;
    type.attr("WINDOW_BACKGROUND_COLOR") = easyvrui::render_style::WINDOW_BACKGROUND_COLOR;
    type.attr("WINDOW_TITLE_BACKGROUND_COLOR") = easyvrui::render_style::WINDOW_TITLE_BACKGROUND_COLOR;
    type.attr("HOVER_OVERLAY_COLOR") = easyvrui::render_style::HOVER_OVERLAY_COLOR;
    type.attr("FOCUSED_OUTLINE_COLOR") = easyvrui::render_style::FOCUSED_OUTLINE_COLOR;
    type.attr("HOVERED_OUTLINE_COLOR") = easyvrui::render_style::HOVERED_OUTLINE_COLOR;
    type.attr("NORMAL_OUTLINE_COLOR") = easyvrui::render_style::NORMAL_OUTLINE_COLOR;
    type.attr("SELECTED_ITEM_BACKGROUND_COLOR") = easyvrui::render_style::SELECTED_ITEM_BACKGROUND_COLOR;
    type.attr("HOVERED_ITEM_BACKGROUND_COLOR") = easyvrui::render_style::HOVERED_ITEM_BACKGROUND_COLOR;
    type.attr("ITEM_LIST_OUTLINE_COLOR") = easyvrui::render_style::ITEM_LIST_OUTLINE_COLOR;
    type.attr("TEXT_SELECTION_BACKGROUND_COLOR") = easyvrui::render_style::TEXT_SELECTION_BACKGROUND_COLOR;
    type.attr("CLOSE_BUTTON_HOVER_COLOR") = easyvrui::render_style::CLOSE_BUTTON_HOVER_COLOR;
    type.attr("WINDOW_OUTLINE_COLOR") = easyvrui::render_style::WINDOW_OUTLINE_COLOR;
    type.attr("BLOCKED_WINDOW_OVERLAY_COLOR") = easyvrui::render_style::BLOCKED_WINDOW_OVERLAY_COLOR;
    type.attr("COLOR_RGB_MASK") = easyvrui::render_style::COLOR_RGB_MASK;
    type.attr("COLOR_ALPHA_MASK") = easyvrui::render_style::COLOR_ALPHA_MASK;
    type.attr("DISABLED_ALPHA_DIVISOR") = easyvrui::render_style::DISABLED_ALPHA_DIVISOR;
    type.attr("DEFAULT_TAB_SIZE") = easyvrui::render_style::DEFAULT_TAB_SIZE;
    type.attr("DEFAULT_ROW_HEIGHT") = easyvrui::render_style::DEFAULT_ROW_HEIGHT;
    type.attr("DEFAULT_WINDOW_WIDTH") = easyvrui::render_style::DEFAULT_WINDOW_WIDTH;
    type.attr("DEFAULT_WINDOW_HEIGHT") = easyvrui::render_style::DEFAULT_WINDOW_HEIGHT;
    type.attr("WINDOW_TITLE_FONT_SIZE") = easyvrui::render_style::WINDOW_TITLE_FONT_SIZE;
    type.attr("LOGICAL_PIXELS_PER_METER") = easyvrui::render_style::LOGICAL_PIXELS_PER_METER;
    type.attr("DEFAULT_PHYSICAL_SCALE") = easyvrui::render_style::DEFAULT_PHYSICAL_SCALE;
    type.attr("NORMAL_OUTLINE_THICKNESS") = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS;
    type.attr("FOCUSED_OUTLINE_THICKNESS") = easyvrui::render_style::FOCUSED_OUTLINE_THICKNESS;
    type.attr("TEXT_HORIZONTAL_PADDING") = easyvrui::render_style::TEXT_HORIZONTAL_PADDING;
    type.attr("BUTTON_HORIZONTAL_PADDING") = easyvrui::render_style::BUTTON_HORIZONTAL_PADDING;
    type.attr("COMBOBOX_BUTTON_WIDTH") = easyvrui::render_style::COMBOBOX_BUTTON_WIDTH;
    type.attr("INPUT_BAR_HEIGHT") = easyvrui::render_style::INPUT_BAR_HEIGHT;
    type.attr("INPUT_BAR_MINIMUM_WIDTH") = easyvrui::render_style::INPUT_BAR_MINIMUM_WIDTH;
    type.attr("INPUT_BAR_PADDING") = easyvrui::render_style::INPUT_BAR_PADDING;
    type.attr("INPUT_BAR_COLUMN_GAP") = easyvrui::render_style::INPUT_BAR_COLUMN_GAP;
    type.attr("INPUT_BAR_FONT_SIZE") = easyvrui::render_style::INPUT_BAR_FONT_SIZE;
    type.attr("INPUT_BAR_SWITCH_MINIMUM_WIDTH") = easyvrui::render_style::INPUT_BAR_SWITCH_MINIMUM_WIDTH;
    type.attr("COMBOBOX_ARROW_CENTER_OFFSET") = easyvrui::render_style::COMBOBOX_ARROW_CENTER_OFFSET;
    type.attr("COMBOBOX_ARROW_HORIZONTAL_RADIUS") = easyvrui::render_style::COMBOBOX_ARROW_HORIZONTAL_RADIUS;
    type.attr("COMBOBOX_ARROW_VERTICAL_RADIUS") = easyvrui::render_style::COMBOBOX_ARROW_VERTICAL_RADIUS;
    type.attr("COMBOBOX_ARROW_THICKNESS") = easyvrui::render_style::COMBOBOX_ARROW_THICKNESS;
    type.attr("TEXTBOX_SCROLL_PADDING") = easyvrui::render_style::TEXTBOX_SCROLL_PADDING;
    type.attr("TEXTBOX_SELECTION_VERTICAL_PADDING") = easyvrui::render_style::TEXTBOX_SELECTION_VERTICAL_PADDING;
    type.attr("TEXTBOX_TEXT_TRAILING_PADDING") = easyvrui::render_style::TEXTBOX_TEXT_TRAILING_PADDING;
    type.attr("TEXTBOX_CARET_VERTICAL_PADDING") = easyvrui::render_style::TEXTBOX_CARET_VERTICAL_PADDING;
    type.attr("TEXTBOX_CARET_THICKNESS") = easyvrui::render_style::TEXTBOX_CARET_THICKNESS;
    type.attr("TEXTBOX_LINE_HEIGHT_RATIO") = easyvrui::render_style::TEXTBOX_LINE_HEIGHT_RATIO;
    type.attr("SCROLLBAR_WIDTH") = easyvrui::render_style::SCROLLBAR_WIDTH;
    type.attr("SCROLLBAR_MINIMUM_THUMB_SIZE") = easyvrui::render_style::SCROLLBAR_MINIMUM_THUMB_SIZE;
    type.attr("SCROLLBAR_TRACK_COLOR") = easyvrui::render_style::SCROLLBAR_TRACK_COLOR;
    type.attr("SCROLLBAR_THUMB_COLOR") = easyvrui::render_style::SCROLLBAR_THUMB_COLOR;
    type.attr("WINDOW_TITLE_HEIGHT") = easyvrui::render_style::WINDOW_TITLE_HEIGHT;
    type.attr("WINDOW_TITLE_LEFT_PADDING") = easyvrui::render_style::WINDOW_TITLE_LEFT_PADDING;
    type.attr("WINDOW_TITLE_ICON_SIZE") = easyvrui::render_style::WINDOW_TITLE_ICON_SIZE;
    type.attr("WINDOW_TITLE_ICON_GAP") = easyvrui::render_style::WINDOW_TITLE_ICON_GAP;
    type.attr("WINDOW_TITLE_RIGHT_PADDING") = easyvrui::render_style::WINDOW_TITLE_RIGHT_PADDING;
    type.attr("WINDOW_CLOSE_BUTTON_WIDTH") = easyvrui::render_style::WINDOW_CLOSE_BUTTON_WIDTH;
    type.attr("WINDOW_TRACKING_BUTTON_WIDTH") = easyvrui::render_style::WINDOW_TRACKING_BUTTON_WIDTH;
    type.attr("WINDOW_TRACKING_POPUP_WIDTH") = easyvrui::render_style::WINDOW_TRACKING_POPUP_WIDTH;
    type.attr("WINDOW_TRACKING_ROW_HEIGHT") = easyvrui::render_style::WINDOW_TRACKING_ROW_HEIGHT;
    type.attr("WINDOW_CLOSE_ICON_NEAR_OFFSET") = easyvrui::render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET;
    type.attr("WINDOW_CLOSE_ICON_FAR_OFFSET") = easyvrui::render_style::WINDOW_CLOSE_ICON_FAR_OFFSET;
    type.attr("WINDOW_CLOSE_ICON_THICKNESS") = easyvrui::render_style::WINDOW_CLOSE_ICON_THICKNESS;
    type.attr("WINDOW_RESIZE_OUTER_OFFSET") = easyvrui::render_style::WINDOW_RESIZE_OUTER_OFFSET;
    type.attr("WINDOW_RESIZE_LONG_INNER_OFFSET") = easyvrui::render_style::WINDOW_RESIZE_LONG_INNER_OFFSET;
    type.attr("WINDOW_RESIZE_SHORT_INNER_OFFSET") = easyvrui::render_style::WINDOW_RESIZE_SHORT_INNER_OFFSET;
    type.attr("WINDOW_OUTLINE_INSET") = easyvrui::render_style::WINDOW_OUTLINE_INSET;
    type.attr("WINDOW_OUTLINE_THICKNESS") = easyvrui::render_style::WINDOW_OUTLINE_THICKNESS;
    type.attr("POPUP_BOTTOM_MARGIN") = easyvrui::render_style::POPUP_BOTTOM_MARGIN;
    type.attr("POPUP_MAXIMUM_VISIBLE_ITEM_COUNT") = easyvrui::render_style::POPUP_MAXIMUM_VISIBLE_ITEM_COUNT;
    type.attr("WINDOW_RESIZE_HIT_SIZE") = easyvrui::render_style::WINDOW_RESIZE_HIT_SIZE;
}

void python_diagnostic_binding::translate_standard_exception(py::handle type, const exception &error)
{
    auto diagnostic = python_error::get_caller_diagnostic();
    string message = diagnostic.get_message({}, error.what());
    auto value = py::reinterpret_borrow<py::object>(type)(message);
    initialize_error(value, message, diagnostic, {}, {}, py::none());
    PyErr_SetObject(type.ptr(), value.ptr());
}

void python_diagnostic_binding::translate_exception(exception_ptr error)
{
    try
    {
        rethrow_exception(error);
    }
    catch(const easyvrui::engine_error &failure)
    {
        auto type = get_exception_class(exception_type_t::engine);
        auto value = create_error(type, failure.what(), failure, string(easyvrui::get_language_key(failure.get_key())), failure.get_argument_list());
        PyErr_SetObject(type.ptr(), value.ptr());
    }
    catch(const easyvrui::request_error &failure)
    {
        auto type = get_exception_class(exception_type_t::request);
        auto value = create_error(type, failure.what(), failure, failure.get_language_key(), failure.get_argument_list());
        PyErr_SetObject(type.ptr(), value.ptr());
    }
    catch(const easyvrui::localized_invalid_argument &failure)
    {
        auto type = get_exception_class(exception_type_t::invalid_argument);
        auto value = create_error(type, failure.what(), failure, string(easyvrui::get_language_key(failure.get_language_key())), failure.get_argument_list());
        PyErr_SetObject(type.ptr(), value.ptr());
    }
    catch(const easyvrui::localized_runtime_error &failure)
    {
        auto type = get_exception_class(exception_type_t::runtime);
        auto value = create_error(type, failure.what(), failure, string(easyvrui::get_language_key(failure.get_language_key())), failure.get_argument_list());
        PyErr_SetObject(type.ptr(), value.ptr());
    }
    catch(const py::error_already_set &)
    {
        throw;
    }
    catch(const py::builtin_exception &)
    {
        throw;
    }
    catch(const bad_alloc &failure)
    {
        translate_standard_exception(py::handle(PyExc_MemoryError), failure);
    }
    catch(const domain_error &failure)
    {
        translate_standard_exception(py::handle(PyExc_ValueError), failure);
    }
    catch(const invalid_argument &failure)
    {
        translate_standard_exception(py::handle(PyExc_ValueError), failure);
    }
    catch(const length_error &failure)
    {
        translate_standard_exception(py::handle(PyExc_ValueError), failure);
    }
    catch(const out_of_range &failure)
    {
        translate_standard_exception(py::handle(PyExc_IndexError), failure);
    }
    catch(const range_error &failure)
    {
        translate_standard_exception(py::handle(PyExc_ValueError), failure);
    }
    catch(const overflow_error &failure)
    {
        translate_standard_exception(py::handle(PyExc_OverflowError), failure);
    }
    catch(const exception &failure)
    {
        translate_standard_exception(py::handle(PyExc_RuntimeError), failure);
    }
}

void python_diagnostic_binding::bind_type_list(py::module_ &module)
{
    bind_diagnostic_type(module);
    bind_exception_type(module);
    bind_style_type(module);
}