#include "python_property_binding.h"
#include "python_rect.h"
#include "easyvrui/common/color.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/value.h"
#include "easyvrui/control/reference_object.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/grid.h"
#include "easyvrui/control/window.h"
#include "easyvrui/geometry/vec3.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <variant>
#include <vector>

using namespace std;

pybind11::object python_property_binding::get_reference_value(const easyvrui::reference_object_t &value)
{
    return pybind11::cast(value);
}

easyvrui::tab_position_t python_property_binding::get_tab_position(pybind11::handle value)
{
    if(!pybind11::isinstance<pybind11::str>(value))
    {
        easyvrui::REQUIRE(pybind11::isinstance<easyvrui::tab_position_t>(value), easyvrui::error_key_t::property_type_mismatch);
        return value.cast<easyvrui::tab_position_t>();
    }

    auto text = value.cast<string>();

    if(text == "top")
    {
        return easyvrui::tab_position_t::top;
    }

    if(text == "bottom")
    {
        return easyvrui::tab_position_t::bottom;
    }

    if(text == "left")
    {
        return easyvrui::tab_position_t::left;
    }

    if(text == "right")
    {
        return easyvrui::tab_position_t::right;
    }

    easyvrui::fail(easyvrui::error_key_t::property_type_mismatch);
}

easyvrui::startup_position_t python_property_binding::get_startup_position(pybind11::handle value)
{
    if(!pybind11::isinstance<pybind11::str>(value))
    {
        easyvrui::REQUIRE(pybind11::isinstance<easyvrui::startup_position_t>(value), easyvrui::error_key_t::property_type_mismatch);
        return value.cast<easyvrui::startup_position_t>();
    }

    auto text = value.cast<string>();
    easyvrui::REQUIRE((text == "none") || (text == "center"), easyvrui::error_key_t::property_type_mismatch);
    return (text == "none") ? easyvrui::startup_position_t::none : easyvrui::startup_position_t::center;
}

easyvrui::reference_object_t python_property_binding::get_reference(pybind11::handle value)
{
    if(pybind11::isinstance<easyvrui::reference_object_t>(value))
    {
        return value.cast<easyvrui::reference_object_t>();
    }

    if(pybind11::isinstance<easyvrui::reference_object_type_t>(value))
    {
        return easyvrui::reference_object_t{value.cast<easyvrui::reference_object_type_t>()};
    }

    easyvrui::REQUIRE(pybind11::isinstance<pybind11::str>(value), easyvrui::error_key_t::property_type_mismatch);
    return easyvrui::reference_object_t{easyvrui::parse_reference_object_type(value.cast<u32string>())};
}

pybind11::object python_property_binding::encode_value(const easyvrui::property_value &value)
{
    return visit([](const auto &item) -> pybind11::object
    {
        using value_type = remove_cvref_t<decltype(item)>;

        if constexpr(is_same_v<value_type, monostate>)
        {
            return pybind11::none();
        }
        else if constexpr(is_same_v<value_type, easyvrui::rectangle_t>)
        {
            return pybind11::cast(python_rect(item));
        }
        else if constexpr(is_same_v<value_type, easyvrui::reference_object_t>)
        {
            return get_reference_value(item);
        }
        else if constexpr(is_same_v<value_type, set<easyvrui::reference_object_type_t>>)
        {
            pybind11::set result;

            for(auto mode : item)
            {
                result.add(pybind11::cast(mode));
            }

            return result;
        }
        else
        {
            return pybind11::cast(item);
        }
    },
    value);
}

easyvrui::property_value python_property_binding::decode_value(pybind11::handle value)
{
    if(value.is_none())
    {
        return monostate{};
    }

    if(pybind11::isinstance<pybind11::bool_>(value))
    {
        return value.cast<bool>();
    }

    if(pybind11::isinstance<pybind11::str>(value))
    {
        return value.cast<u32string>();
    }

    if(pybind11::isinstance<pybind11::int_>(value))
    {
        int32_t negative = PyObject_RichCompareBool(value.ptr(), pybind11::int_(0).ptr(), Py_LT);

        if(negative < 0)
        {
            throw pybind11::error_already_set();
        }

        return (negative != 0) ? easyvrui::property_value(value.cast<int64_t>()) : easyvrui::property_value(value.cast<uint64_t>());
    }

    if(pybind11::isinstance<pybind11::float_>(value))
    {
        constexpr string_view JSON_VALUE_NAME = "value";
        double number = value.cast<double>();
        easyvrui::REQUIRE(isfinite(number), easyvrui::error_key_t::finite_number_required, string(JSON_VALUE_NAME));
        return number;
    }

    if(pybind11::isinstance<easyvrui::reference_object_t>(value))
    {
        return value.cast<easyvrui::reference_object_t>();
    }

    if(pybind11::isinstance<easyvrui::font_t>(value))
    {
        return value.cast<easyvrui::font_t>();
    }

    if(pybind11::isinstance<python_rect>(value))
    {
        return value.cast<const python_rect &>().get_value();
    }

    if(pybind11::isinstance<easyvrui::vec3_t>(value))
    {
        return value.cast<easyvrui::vec3_t>();
    }

    if(pybind11::isinstance<easyvrui::color_t>(value))
    {
        return value.cast<easyvrui::color_t>().value;
    }

    if(pybind11::isinstance<easyvrui::tab_position_t>(value))
    {
        return value.cast<easyvrui::tab_position_t>();
    }

    if(pybind11::isinstance<easyvrui::startup_position_t>(value))
    {
        return value.cast<easyvrui::startup_position_t>();
    }

    if(pybind11::isinstance<easyvrui::grid_selection_mode_t>(value))
    {
        return value.cast<easyvrui::grid_selection_mode_t>();
    }

    if(pybind11::isinstance<pybind11::set>(value) || (PyFrozenSet_Check(value.ptr()) != 0))
    {
        set<easyvrui::reference_object_type_t> result;

        for(auto item : pybind11::reinterpret_borrow<pybind11::iterable>(value))
        {
            result.insert(get_reference(item).type);
        }

        return result;
    }

    if(pybind11::isinstance<pybind11::list>(value) || pybind11::isinstance<pybind11::tuple>(value))
    {
        auto item_list = pybind11::reinterpret_borrow<pybind11::sequence>(value);
        bool is_string_list = true;
        bool is_integer_list = true;
        bool has_negative_integer = false;

        for(auto item : item_list)
        {
            bool is_boolean = pybind11::isinstance<pybind11::bool_>(item);
            is_string_list = is_string_list && pybind11::isinstance<pybind11::str>(item);
            is_integer_list = is_integer_list && (pybind11::isinstance<pybind11::int_>(item) && !is_boolean);
            easyvrui::REQUIRE(!is_boolean, easyvrui::error_key_t::property_type_mismatch);

            if(is_integer_list)
            {
                int32_t negative = PyObject_RichCompareBool(item.ptr(), pybind11::int_(0).ptr(), Py_LT);

                if(negative < 0)
                {
                    throw pybind11::error_already_set();
                }

                has_negative_integer = has_negative_integer || (negative != 0);
            }
        }

        if(is_string_list)
        {
            return item_list.cast<vector<u32string>>();
        }

        if(is_integer_list)
        {
            return has_negative_integer ? easyvrui::property_value(item_list.cast<vector<int64_t>>()) : easyvrui::property_value(item_list.cast<vector<uint64_t>>());
        }

        constexpr string_view JSON_VALUE_NAME = "value";
        auto result = item_list.cast<vector<double>>();

        for(double item : result)
        {
            easyvrui::REQUIRE(isfinite(item), easyvrui::error_key_t::finite_number_required, string(JSON_VALUE_NAME));
        }

        return result;
    }

    easyvrui::fail(easyvrui::error_key_t::property_type_mismatch);
}

easyvrui::json python_property_binding::convert_to_json(pybind11::handle value)
{
    struct conversion_frame_t
    {
        PyObject *source;
        easyvrui::json result;
        size_t index = 0u;
        Py_ssize_t position = 0;
        string key;
    };

    auto is_container = [](PyObject *item)
    {
        return (PyDict_Check(item) != 0) || ((PyList_Check(item) != 0) || (PyTuple_Check(item) != 0));
    };

    if(!is_container(value.ptr()))
    {
        return convert_json_scalar(value);
    }

    vector<conversion_frame_t> frame_list;
    unordered_set<PyObject *> active_container_set;
    active_container_set.insert(value.ptr());
    frame_list.push_back(conversion_frame_t{value.ptr(), PyDict_Check(value.ptr()) ? easyvrui::json::object() : easyvrui::json::array()});

    while(!frame_list.empty())
    {
        auto &frame = frame_list.back();
        PyObject *child = nullptr;
        string child_key;

        if(PyDict_Check(frame.source))
        {
            PyObject *key = nullptr;

            if(PyDict_Next(frame.source, &frame.position, &key, &child) == 0)
            {
                child = nullptr;
            }
            else
            {
                child_key = pybind11::cast<string>(pybind11::handle(key));
            }
        }
        else
        {
            size_t count = PyTuple_Check(frame.source) ? static_cast<size_t>(PyTuple_GET_SIZE(frame.source)) : static_cast<size_t>(PyList_GET_SIZE(frame.source));

            if(frame.index < count)
            {
                child = PyTuple_Check(frame.source) ? PyTuple_GET_ITEM(frame.source, static_cast<Py_ssize_t>(frame.index)) : PyList_GET_ITEM(frame.source, static_cast<Py_ssize_t>(frame.index));
                frame.index++;
            }
        }

        if(child == nullptr)
        {
            auto completed = std::move(frame.result);
            auto completed_key = std::move(frame.key);
            active_container_set.erase(frame.source);
            frame_list.pop_back();

            if(frame_list.empty())
            {
                return completed;
            }

            auto &parent = frame_list.back();

            if(PyDict_Check(parent.source))
            {
                parent.result[completed_key] = std::move(completed);
            }
            else
            {
                parent.result.push_back(std::move(completed));
            }

            continue;
        }

        if(is_container(child))
        {
            bool inserted = active_container_set.insert(child).second;
            easyvrui::REQUIRE(inserted, easyvrui::error_key_t::cyclic_json_container);
            frame_list.push_back(conversion_frame_t{child, PyDict_Check(child) ? easyvrui::json::object() : easyvrui::json::array(), 0u, 0, std::move(child_key)});
            continue;
        }

        auto converted = convert_json_scalar(pybind11::handle(child));

        if(PyDict_Check(frame.source))
        {
            frame.result[child_key] = std::move(converted);
        }
        else
        {
            frame.result.push_back(std::move(converted));
        }
    }

    return nullptr;
}

easyvrui::json python_property_binding::convert_json_scalar(pybind11::handle value)
{
    if(value.is_none())
    {
        return nullptr;
    }

    if(pybind11::isinstance<pybind11::bool_>(value))
    {
        return value.cast<bool>();
    }

    if(pybind11::isinstance<pybind11::str>(value))
    {
        return value.cast<string>();
    }

    if(pybind11::isinstance<pybind11::int_>(value))
    {
        auto number = decode_value(value);
        return holds_alternative<int64_t>(number) ? easyvrui::json(get<int64_t>(number)) : easyvrui::json(get<uint64_t>(number));
    }

    if(pybind11::isinstance<pybind11::float_>(value))
    {
        constexpr string_view JSON_VALUE_NAME = "value";
        double number = value.cast<double>();
        easyvrui::REQUIRE(isfinite(number), easyvrui::error_key_t::finite_number_required, string(JSON_VALUE_NAME));
        return number;
    }

    if(pybind11::isinstance<pybind11::bytes>(value))
    {
        string byte_buffer = value.cast<string>();
        return easyvrui::json::binary(vector<uint8_t>(byte_buffer.begin(), byte_buffer.end()));
    }

    easyvrui::fail(easyvrui::error_key_t::property_type_mismatch);
}

pybind11::object python_property_binding::convert_from_json(const easyvrui::json &value)
{
    struct conversion_frame_t
    {
        const easyvrui::json *source;
        easyvrui::json::const_iterator iterator;
        pybind11::object result;
    };

    if(!value.is_structured())
    {
        return convert_json_scalar(value);
    }

    pybind11::object result = value.is_array() ? pybind11::object(pybind11::list()) : pybind11::object(pybind11::dict());
    vector<conversion_frame_t> frame_list;
    frame_list.push_back(conversion_frame_t{&value, value.begin(), result});

    while(!frame_list.empty())
    {
        auto &frame = frame_list.back();

        if(frame.iterator == frame.source->end())
        {
            frame_list.pop_back();
            continue;
        }

        auto iterator = frame.iterator;
        frame.iterator++;
        const auto &child = iterator.value();
        pybind11::object converted = child.is_structured() ? (child.is_array() ? pybind11::object(pybind11::list()) : pybind11::object(pybind11::dict())) : convert_json_scalar(child);

        if(frame.source->is_array())
        {
            pybind11::reinterpret_borrow<pybind11::list>(frame.result).append(converted);
        }
        else
        {
            pybind11::reinterpret_borrow<pybind11::dict>(frame.result)[pybind11::str(iterator.key())] = converted;
        }

        if(child.is_structured())
        {
            frame_list.push_back(conversion_frame_t{&child, child.begin(), std::move(converted)});
        }
    }

    return result;
}

pybind11::object python_property_binding::convert_json_scalar(const easyvrui::json &value)
{
    if(value.is_null())
    {
        return pybind11::none();
    }

    if(value.is_boolean())
    {
        return pybind11::bool_(value.get<bool>());
    }

    if(value.is_number_unsigned())
    {
        return pybind11::int_(value.get<uint64_t>());
    }

    if(value.is_number_integer())
    {
        return pybind11::int_(value.get<int64_t>());
    }

    if(value.is_number_float())
    {
        return pybind11::float_(value.get<double>());
    }

    if(value.is_string())
    {
        return pybind11::str(value.get<string>());
    }

    if(value.is_binary())
    {
        const auto &byte_buffer = value.get_binary();
        return pybind11::bytes(reinterpret_cast<const char *>(byte_buffer.data()), byte_buffer.size());
    }

    easyvrui::fail(easyvrui::error_key_t::property_type_mismatch);
}