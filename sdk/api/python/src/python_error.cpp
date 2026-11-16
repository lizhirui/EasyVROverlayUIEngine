#include "python_error.h"
#include "python_diagnostic_binding.h"
#include "easyvrui/localization/language_pack.h"
#include <pybind11/stl.h>
#include <Python.h>
#include <cstdint>
#include <source_location>
#include <exception>
#include <string>
#include <vector>

using namespace std;

easyvrui::error_diagnostic python_error::get_caller_diagnostic(const source_location &location)
{
    auto frame = PyEval_GetFrame();

    if(frame == nullptr)
    {
        return easyvrui::error_diagnostic(location);
    }

    auto code = pybind11::reinterpret_steal<pybind11::object>(reinterpret_cast<PyObject *>(PyFrame_GetCode(frame)));
    int32_t line = PyFrame_GetLineNumber(frame);
    int32_t start_line = 0;
    int32_t start_column = 0;
    int32_t end_line = 0;
    int32_t end_column = 0;
    int32_t instruction = PyFrame_GetLasti(frame);
    uint64_t column = 0u;

    if((instruction >= 0) && (PyCode_Addr2Location(reinterpret_cast<PyCodeObject *>(code.ptr()), instruction, &start_line, &start_column, &end_line, &end_column) != 0))
    {
        if(start_line > 0)
        {
            line = start_line;
        }

        if(start_column >= 0)
        {
            column = static_cast<uint64_t>(start_column) + uint64_t{1u};
        }
    }

    return easyvrui::error_diagnostic(code.attr("co_filename").cast<string>(), (line > 0) ? static_cast<uint64_t>(line) : uint64_t{0u}, column, code.attr("co_name").cast<string>(), {});
}

pybind11::object python_error::create_error(pybind11::handle type, const string &key, const vector<string> &argument_list, const easyvrui::error_diagnostic &diagnostic)
{
    string detail = key;

    try
    {
        detail = easyvrui::language_pack::get_current().get_message(key, argument_list);
    }
    catch(const exception &)
    {
    }

    auto message = diagnostic.get_message(key, detail);
    auto failure = dynamic_cast<const exception *>(&diagnostic);

    if((detail == key) && (failure != nullptr))
    {
        message = failure->what();
    }

    if(python_diagnostic_binding::is_error_type(type))
    {
        return python_diagnostic_binding::create_error(type, message, diagnostic, key, argument_list);
    }

    auto result = pybind11::reinterpret_borrow<pybind11::object>(type)(message);
    result.attr("language_key") = key;
    result.attr("argument_list") = pybind11::cast(argument_list);
    result.attr("file") = diagnostic.get_file();
    result.attr("line") = diagnostic.get_line();
    result.attr("column") = diagnostic.get_column();
    result.attr("function") = diagnostic.get_function();
    result.attr("condition") = diagnostic.get_condition();
    return result;
}

void python_error::raise_error(pybind11::handle type, const string &key, const vector<string> &argument_list, const easyvrui::error_diagnostic &diagnostic)
{
    auto value = create_error(type, key, argument_list, diagnostic);
    PyErr_SetObject(type.ptr(), value.ptr());
    throw pybind11::error_already_set();
}