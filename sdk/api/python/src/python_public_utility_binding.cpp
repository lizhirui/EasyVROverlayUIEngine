#include "python_public_utility_binding.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/common/value.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

void python_public_utility_binding::bind_function_list(pybind11::module_ &module)
{
    module.def("format_text", &easyvrui::format_text, pybind11::arg("pattern"), pybind11::arg("argument_list"));
    module.def("validate_name", &easyvrui::validate_name, pybind11::arg("name"));
    module.def("convert_to_coordinate", &easyvrui::convert_to_coordinate, pybind11::arg("value"));
    module.def("get_base64_encoded_size", &easyvrui::get_base64_encoded_size, pybind11::arg("byte_count"));

    module.def("is_valid_unicode_scalar", [](uint32_t value)
    {
        return easyvrui::is_valid_unicode_scalar(static_cast<char32_t>(value));
    },
    pybind11::arg("value"));

    module.def("encode_base64", [](const pybind11::bytes &value)
    {
        const auto *data = reinterpret_cast<const uint8_t *>(PyBytes_AS_STRING(value.ptr()));
        size_t size = static_cast<size_t>(PyBytes_GET_SIZE(value.ptr()));
        return easyvrui::encode_base64(std::span<const uint8_t>(data, size));
    },
    pybind11::arg("byte_buffer"));

    module.def("decode_base64", [](const std::string &text)
    {
        auto result = easyvrui::decode_base64(text);
        return pybind11::bytes(reinterpret_cast<const char *>(result.data()), result.size());
    },
    pybind11::arg("text"));

    module.def("convert_byte_buffer_to_hex", [](const pybind11::bytes &value)
    {
        const auto *data = reinterpret_cast<const uint8_t *>(PyBytes_AS_STRING(value.ptr()));
        size_t size = static_cast<size_t>(PyBytes_GET_SIZE(value.ptr()));
        return easyvrui::convert_byte_buffer_to_hex(data, size);
    },
    pybind11::arg("data"));
}