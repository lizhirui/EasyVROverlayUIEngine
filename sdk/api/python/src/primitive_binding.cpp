#include "primitive_binding.h"
#include "easyvr/common/value.h"
#include "easyvr/serialization/protocol_key.h"
#include "python_drawing_resource_binding.h"
#include "python_property_binding.h"
#include "drawing_buffer.h"
#include "drawing_path.h"
#include "driver/process/application_environment.h"
#include "driver/text/text_engine.h"
#include "easyvr/localization/error.h"
#include <Python.h>
#include <json.hpp>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std;

class primitive_binding::implementation
{
    private:
        enum class operation_t : uint64_t
        {
            fill = 0u,
            outline = 1u,
            line = 2u,
            text = 3u,
            push_clip = 4u,
            pop_clip = 5u,
            fill_ellipse = 6u,
            outline_ellipse = 7u,
            fill_rounded_rectangle = 8u,
            outline_rounded_rectangle = 9u,
            draw_image = 10u,
            fill_path = 11u,
            outline_path = 12u
        };

        static constexpr size_t OPERATION_INDEX = 0u;
        static constexpr size_t FIRST_COORDINATE_INDEX = 1u;
        static constexpr size_t SECOND_COORDINATE_INDEX = 2u;
        static constexpr size_t THIRD_COORDINATE_INDEX = 3u;
        static constexpr size_t FOURTH_COORDINATE_INDEX = 4u;
        static constexpr size_t COLOR_INDEX = 5u;
        static constexpr size_t THICKNESS_INDEX = 6u;
        static constexpr size_t CENTER_INDEX = 6u;
        static constexpr size_t TEXT_INDEX = 7u;
        static constexpr size_t FAMILY_INDEX = 8u;
        static constexpr size_t FONT_SIZE_INDEX = 9u;
        static constexpr size_t BOLD_INDEX = 10u;
        static constexpr size_t ITALIC_INDEX = 11u;
        static constexpr size_t FILL_ARGUMENT_COUNT = 6u;
        static constexpr size_t STROKE_ARGUMENT_COUNT = 7u;
        static constexpr size_t TEXT_ARGUMENT_COUNT = 12u;
        static constexpr size_t CLIP_ARGUMENT_COUNT = 5u;
        static constexpr size_t POP_ARGUMENT_COUNT = 1u;
        static constexpr size_t ROUNDED_RADIUS_X_INDEX = 5u;
        static constexpr size_t ROUNDED_RADIUS_Y_INDEX = 6u;
        static constexpr size_t ROUNDED_COLOR_INDEX = 7u;
        static constexpr size_t ROUNDED_THICKNESS_INDEX = 8u;
        static constexpr size_t ROUNDED_FILL_ARGUMENT_COUNT = 8u;
        static constexpr size_t ROUNDED_OUTLINE_ARGUMENT_COUNT = 9u;
        static constexpr size_t IMAGE_WIDTH_INDEX = 5u;
        static constexpr size_t IMAGE_HEIGHT_INDEX = 6u;
        static constexpr size_t IMAGE_PIXEL_DATA_INDEX = 7u;
        static constexpr size_t IMAGE_OPACITY_INDEX = 8u;
        static constexpr size_t IMAGE_ARGUMENT_COUNT = 9u;
        static constexpr size_t PATH_VALUE_INDEX = 1u;
        static constexpr size_t PATH_COLOR_INDEX = 2u;
        static constexpr size_t PATH_THICKNESS_INDEX = 3u;
        static constexpr size_t PATH_FILL_ARGUMENT_COUNT = 3u;
        static constexpr size_t PATH_OUTLINE_ARGUMENT_COUNT = 4u;
        static constexpr size_t PRESENT_WINDOW_LIST_INDEX = 0u;
        static constexpr size_t PRESENT_SESSION_INDEX = 1u;
        static constexpr size_t PRESENT_TOKEN_INDEX = 2u;
        static constexpr size_t PRESENT_ID_INDEX = 3u;
        static constexpr size_t MEASURE_TEXT_INDEX = 0u;
        static constexpr size_t MEASURE_FAMILY_INDEX = 1u;
        static constexpr size_t MEASURE_FONT_SIZE_INDEX = 2u;
        static constexpr size_t MEASURE_BOLD_INDEX = 3u;
        static constexpr size_t MEASURE_ITALIC_INDEX = 4u;
        static constexpr size_t MEASURE_POSITION_INDEX = 5u;
        static thread_local unique_ptr<text_engine> text;

        [[noreturn]] static void fail_conversion()
        {
            throw easyvr::localized_invalid_argument(easyvr::language_key_t::operation_failed);
        }

        static text_engine &get_text_engine()
        {
            if(!text)
            {
                text = make_unique<text_engine>();
            }

            return *text;
        }

        template <typename callback_type>
        static PyObject *invoke_callback(callback_type callback)
        {
            try
            {
                return callback();
            }
            catch(const exception &error)
            {
                if(!PyErr_Occurred())
                {
                    PyErr_SetString(PyExc_RuntimeError, error.what());
                }
            }
            catch(...)
            {
                if(!PyErr_Occurred())
                {
                    PyErr_SetString(PyExc_RuntimeError, easyvr::get_localized_error(easyvr::language_key_t::unknown).c_str());
                }
            }

            return nullptr;
        }

        static size_t get_size(PyObject *value)
        {
            if(PyTuple_Check(value))
            {
                return static_cast<size_t>(PyTuple_GET_SIZE(value));
            }

            if(PyList_Check(value))
            {
                return static_cast<size_t>(PyList_GET_SIZE(value));
            }

            fail_conversion();
        }

        static PyObject *get_item(PyObject *value, size_t index)
        {
            if(index >= get_size(value))
            {
                fail_conversion();
            }

            return PyTuple_Check(value) ? PyTuple_GET_ITEM(value, static_cast<Py_ssize_t>(index)) : PyList_GET_ITEM(value, static_cast<Py_ssize_t>(index));
        }

        static uint64_t get_integer(PyObject *value)
        {
            uint64_t result = static_cast<uint64_t>(PyLong_AsUnsignedLongLong(value));

            if(PyErr_Occurred())
            {
                fail_conversion();
            }

            return result;
        }

        static double get_number(PyObject *value)
        {
            double result = PyFloat_AsDouble(value);

            if(PyErr_Occurred())
            {
                fail_conversion();
            }

            return result;
        }

        static bool get_boolean(PyObject *value)
        {
            int32_t result = PyObject_IsTrue(value);

            if(result < 0)
            {
                fail_conversion();
            }

            return result != 0;
        }

        static string_view get_text(PyObject *value)
        {
            Py_ssize_t count = 0;
            const char *data = PyUnicode_AsUTF8AndSize(value, &count);

            if(data == nullptr)
            {
                fail_conversion();
            }

            return string_view(data, static_cast<size_t>(count));
        }

        static u32string get_u32text(PyObject *value)
        {
            if(!PyUnicode_Check(value))
            {
                fail_conversion();
            }

            Py_ssize_t count = PyUnicode_GET_LENGTH(value);
            u32string result;
            result.reserve(static_cast<size_t>(count));
            int32_t kind = PyUnicode_KIND(value);
            void *data = PyUnicode_DATA(value);

            for(Py_ssize_t i = 0;i < count;i++)
            {
                result.push_back(static_cast<char32_t>(PyUnicode_READ(kind, data, i)));
            }

            return result;
        }

        static nlohmann::json convert_value(PyObject *value)
        {
            if(value == Py_None)
            {
                return nullptr;
            }

            if(PyBool_Check(value))
            {
                return value == Py_True;
            }

            if(PyUnicode_Check(value))
            {
                return string(get_text(value));
            }

            if(PyLong_Check(value))
            {
                int32_t overflow = 0;
                int64_t signed_value = static_cast<int64_t>(PyLong_AsLongLongAndOverflow(value, &overflow));

                if((overflow > 0) || ((overflow == 0) && (signed_value >= int64_t{0})))
                {
                    return get_integer(value);
                }

                if((overflow < 0) || (PyErr_Occurred() != nullptr))
                {
                    fail_conversion();
                }

                return signed_value;
            }

            if(PyFloat_Check(value))
            {
                return get_number(value);
            }

            if(PyBytes_Check(value))
            {
                const auto *begin = reinterpret_cast<const uint8_t *>(PyBytes_AS_STRING(value));
                size_t size = static_cast<size_t>(PyBytes_GET_SIZE(value));
                return nlohmann::json::binary(vector<uint8_t>(begin, begin + size));
            }

            if(PyList_Check(value) || PyTuple_Check(value))
            {
                auto result = nlohmann::json::array();

                for(size_t i = 0u;i < get_size(value);i++)
                {
                    result.push_back(convert_value(get_item(value, i)));
                }

                return result;
            }

            if(PyDict_Check(value))
            {
                auto result = nlohmann::json::object();
                Py_ssize_t position = 0;
                PyObject *key = nullptr;
                PyObject *item = nullptr;

                while(PyDict_Next(value, &position, &key, &item))
                {
                    result[string(get_text(key))] = convert_value(item);
                }

                return result;
            }

            fail_conversion();
        }

        static PyObject *create_byte_buffer(span<const uint8_t> byte_buffer)
        {
            if(byte_buffer.size() > static_cast<size_t>(numeric_limits<Py_ssize_t>::max()))
            {
                fail_conversion();
            }

            return PyBytes_FromStringAndSize(reinterpret_cast<const char *>(byte_buffer.data()), static_cast<Py_ssize_t>(byte_buffer.size()));
        }

        static uint32_t get_color(PyObject *command, size_t index)
        {
            uint64_t value = get_integer(get_item(command, index));

            if(value > static_cast<uint64_t>(numeric_limits<uint32_t>::max()))
            {
                fail_conversion();
            }

            return static_cast<uint32_t>(value);
        }

        static const drawing_path &get_path(PyObject *value)
        {
            pybind11::handle object(value);

            if(!pybind11::isinstance<drawing_path>(object))
            {
                fail_conversion();
            }

            return pybind11::cast<const drawing_path &>(object);
        }

        static size_t get_extended_argument_count(operation_t operation)
        {
            switch(operation)
            {
                case operation_t::fill_ellipse:
                {
                    return FILL_ARGUMENT_COUNT;
                }

                case operation_t::outline_ellipse:
                {
                    return STROKE_ARGUMENT_COUNT;
                }

                case operation_t::fill_rounded_rectangle:
                {
                    return ROUNDED_FILL_ARGUMENT_COUNT;
                }

                case operation_t::outline_rounded_rectangle:
                {
                    return ROUNDED_OUTLINE_ARGUMENT_COUNT;
                }

                case operation_t::draw_image:
                {
                    return IMAGE_ARGUMENT_COUNT;
                }

                case operation_t::fill_path:
                {
                    return PATH_FILL_ARGUMENT_COUNT;
                }

                case operation_t::outline_path:
                {
                    return PATH_OUTLINE_ARGUMENT_COUNT;
                }

                default:
                {
                    fail_conversion();
                }
            }
        }

        static void append_extended_command(drawing_buffer &result, operation_t operation, PyObject *command)
        {
            if(get_size(command) != get_extended_argument_count(operation))
            {
                fail_conversion();
            }

            if((operation == operation_t::fill_path) || (operation == operation_t::outline_path))
            {
                const auto &path = get_path(get_item(command, PATH_VALUE_INDEX));
                uint32_t color = get_color(command, PATH_COLOR_INDEX);

                if(operation == operation_t::fill_path)
                {
                    result.fill_path(path, color);
                }
                else
                {
                    result.outline_path(path, color, get_number(get_item(command, PATH_THICKNESS_INDEX)));
                }

                return;
            }

            double first = get_number(get_item(command, FIRST_COORDINATE_INDEX));
            double second = get_number(get_item(command, SECOND_COORDINATE_INDEX));
            double third = get_number(get_item(command, THIRD_COORDINATE_INDEX));
            double fourth = get_number(get_item(command, FOURTH_COORDINATE_INDEX));

            switch(operation)
            {
                case operation_t::fill_ellipse:
                {
                    result.fill_ellipse(first, second, third, fourth, get_color(command, COLOR_INDEX));
                    break;
                }

                case operation_t::outline_ellipse:
                {
                    result.outline_ellipse(first, second, third, fourth, get_color(command, COLOR_INDEX), get_number(get_item(command, THICKNESS_INDEX)));
                    break;
                }

                case operation_t::fill_rounded_rectangle:
                {
                    result.fill_rounded_rectangle(first, second, third, fourth, get_number(get_item(command, ROUNDED_RADIUS_X_INDEX)), get_number(get_item(command, ROUNDED_RADIUS_Y_INDEX)), get_color(command, ROUNDED_COLOR_INDEX));
                    break;
                }

                case operation_t::outline_rounded_rectangle:
                {
                    result.outline_rounded_rectangle(first, second, third, fourth, get_number(get_item(command, ROUNDED_RADIUS_X_INDEX)), get_number(get_item(command, ROUNDED_RADIUS_Y_INDEX)), get_color(command, ROUNDED_COLOR_INDEX), get_number(get_item(command, ROUNDED_THICKNESS_INDEX)));
                    break;
                }

                case operation_t::draw_image:
                {
                    uint64_t width = get_integer(get_item(command, IMAGE_WIDTH_INDEX));
                    uint64_t height = get_integer(get_item(command, IMAGE_HEIGHT_INDEX));
                    auto pixel_data = python_drawing_resource_binding::get_pixel_data(pybind11::handle(get_item(command, IMAGE_PIXEL_DATA_INDEX)), width, height);
                    result.draw_image(first, second, third, fourth, width, height, span<const uint8_t>(pixel_data), get_number(get_item(command, IMAGE_OPACITY_INDEX)));
                    break;
                }

                default:
                {
                    fail_conversion();
                }
            }
        }

        static PyObject *encode_drawing_list(PyObject *, PyObject *command_list)
        {
            return invoke_callback([&]() -> PyObject *
            {
                drawing_buffer result;

                for(size_t i = 0u;i < get_size(command_list);i++)
                {
                    auto command = get_item(command_list, i);
                    uint64_t raw_operation = get_integer(get_item(command, OPERATION_INDEX));

                    if(raw_operation > static_cast<uint64_t>(operation_t::pop_clip))
                    {
                        if(raw_operation > static_cast<uint64_t>(operation_t::outline_path))
                        {
                            fail_conversion();
                        }

                        try
                        {
                            append_extended_command(result, static_cast<operation_t>(raw_operation), command);
                        }
                        catch(...)
                        {
                            PyErr_Clear();
                            throw;
                        }

                        continue;
                    }

                    auto operation = static_cast<operation_t>(raw_operation);
                    size_t expected = (operation == operation_t::fill) ? FILL_ARGUMENT_COUNT : (((operation == operation_t::outline) || (operation == operation_t::line)) ? STROKE_ARGUMENT_COUNT : ((operation == operation_t::text) ? TEXT_ARGUMENT_COUNT : ((operation == operation_t::push_clip) ? CLIP_ARGUMENT_COUNT : POP_ARGUMENT_COUNT)));

                    if(get_size(command) != expected)
                    {
                        fail_conversion();
                    }

                    if(operation == operation_t::pop_clip)
                    {
                        result.pop_clip();
                        continue;
                    }

                    double first = get_number(get_item(command, FIRST_COORDINATE_INDEX));
                    double second = get_number(get_item(command, SECOND_COORDINATE_INDEX));
                    double third = get_number(get_item(command, THIRD_COORDINATE_INDEX));
                    double fourth = get_number(get_item(command, FOURTH_COORDINATE_INDEX));

                    if(operation == operation_t::push_clip)
                    {
                        result.push_clip(first, second, third, fourth);
                        continue;
                    }

                    uint64_t raw_color = get_integer(get_item(command, COLOR_INDEX));

                    if(raw_color > static_cast<uint64_t>(numeric_limits<uint32_t>::max()))
                    {
                        fail_conversion();
                    }

                    uint32_t color = static_cast<uint32_t>(raw_color);

                    switch(operation)
                    {
                        case operation_t::fill:
                        {
                            result.fill(first, second, third, fourth, color);
                            break;
                        }

                        case operation_t::outline:
                        {
                            result.outline(first, second, third, fourth, color, get_number(get_item(command, THICKNESS_INDEX)));
                            break;
                        }

                        case operation_t::line:
                        {
                            result.draw_line(first, second, third, fourth, color, get_number(get_item(command, THICKNESS_INDEX)));
                            break;
                        }

                        case operation_t::text:
                        {
                            result.draw_text(get_text(get_item(command, TEXT_INDEX)), get_text(get_item(command, FAMILY_INDEX)), get_integer(get_item(command, FONT_SIZE_INDEX)), get_boolean(get_item(command, BOLD_INDEX)), get_boolean(get_item(command, ITALIC_INDEX)), first, second, third, fourth, color, get_boolean(get_item(command, CENTER_INDEX)));
                            break;
                        }
                    }
                }

                return python_property_binding::convert_from_json(result.get_command_list()).release().ptr();
            });
        }

        static PyObject *encode_present_json(PyObject *, PyObject *argument_list)
        {
            return invoke_callback([&]() -> PyObject *
            {
                auto window_list = convert_value(get_item(argument_list, PRESENT_WINDOW_LIST_INDEX));
                uint64_t session = get_integer(get_item(argument_list, PRESENT_SESSION_INDEX));
                string token(get_text(get_item(argument_list, PRESENT_TOKEN_INDEX)));
                uint64_t id = get_integer(get_item(argument_list, PRESENT_ID_INDEX));
                auto message = nlohmann::json{{easyvr::get_common_key(easyvr::common_key_t::message_type), easyvr::get_message_type_key(easyvr::message_type_key_t::request)}, {easyvr::get_common_key(easyvr::common_key_t::id), id}, {easyvr::get_request_key(easyvr::request_key_t::op), easyvr::get_operation_key(easyvr::operation_key_t::present)}, {easyvr::get_common_key(easyvr::common_key_t::session_id), session}, {easyvr::get_common_key(easyvr::common_key_t::session_token), token}, {easyvr::get_request_key(easyvr::request_key_t::window_list), move(window_list)}};
                string payload = easyvr::encode_json(message);
                return create_byte_buffer(span<const uint8_t>{reinterpret_cast<const uint8_t *>(payload.data()), payload.size()});
            });
        }

        static PyObject *measure_text(PyObject *, PyObject *argument_list)
        {
            return invoke_callback([&]() -> PyObject *
            {
                return PyFloat_FromDouble(get_text_engine().measure(get_u32text(get_item(argument_list, MEASURE_TEXT_INDEX)), get_u32text(get_item(argument_list, MEASURE_FAMILY_INDEX)), get_integer(get_item(argument_list, MEASURE_FONT_SIZE_INDEX)), get_boolean(get_item(argument_list, MEASURE_BOLD_INDEX)), get_boolean(get_item(argument_list, MEASURE_ITALIC_INDEX))));
            });
        }

        static PyObject *get_text_index(PyObject *, PyObject *argument_list)
        {
            return invoke_callback([&]() -> PyObject *
            {
                return PyLong_FromUnsignedLongLong(get_text_engine().get_text_index(get_u32text(get_item(argument_list, MEASURE_TEXT_INDEX)), get_u32text(get_item(argument_list, MEASURE_FAMILY_INDEX)), get_integer(get_item(argument_list, MEASURE_FONT_SIZE_INDEX)), get_boolean(get_item(argument_list, MEASURE_BOLD_INDEX)), get_boolean(get_item(argument_list, MEASURE_ITALIC_INDEX)), get_number(get_item(argument_list, MEASURE_POSITION_INDEX))));
            });
        }

        static PyObject *get_grapheme_boundary_list(PyObject *, PyObject *value)
        {
            return invoke_callback([&]() -> PyObject *
            {
                auto boundary_list = get_text_engine().get_grapheme_boundary_list(get_u32text(value));
                PyObject *result = PyList_New(static_cast<Py_ssize_t>(boundary_list.size()));

                if(result == nullptr)
                {
                    return nullptr;
                }

                for(size_t i = 0u;i < boundary_list.size();i++)
                {
                    PyObject *item = PyLong_FromUnsignedLongLong(boundary_list[i]);

                    if(item == nullptr)
                    {
                        Py_DECREF(result);
                        return nullptr;
                    }

                    PyList_SET_ITEM(result, static_cast<Py_ssize_t>(i), item);
                }

                return result;
            });
        }

        static PyObject *get_preferred_language(PyObject *, PyObject *)
        {
            return invoke_callback([]() -> PyObject *
            {
                auto language = get_preferred_ui_language();
                return PyUnicode_DecodeUTF8(language.data(), static_cast<Py_ssize_t>(language.size()), "strict");
            });
        }

    public:
        static void bind_function_list(PyObject *module)
        {
            static PyMethodDef method_table[] = {{"get_preferred_language", get_preferred_language, METH_NOARGS, nullptr}, {"encode_drawing_list", encode_drawing_list, METH_O, nullptr}, {"encode_present_json", encode_present_json, METH_VARARGS, nullptr}, {"measure_text", measure_text, METH_VARARGS, nullptr}, {"get_text_index", get_text_index, METH_VARARGS, nullptr}, {"get_grapheme_boundary_list", get_grapheme_boundary_list, METH_O, nullptr}, {nullptr, nullptr, 0, nullptr}};

            if(PyModule_AddFunctions(module, method_table) < 0)
            {
                throw pybind11::error_already_set();
            }
        }
};

thread_local unique_ptr<text_engine> primitive_binding::implementation::text;

void primitive_binding::bind_function_list(pybind11::module_ &module)
{
    implementation::bind_function_list(module.ptr());
}