#pragma once

#include "python_event_binding.h"
#include "python_property_binding.h"
#include "python_rect.h"
#include "python_render_context.h"
#include "easyvr/common/color.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/common/value.h"
#include "easyvr/control/control.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/property.h"
#include "easyvr/control/reference_object.h"
#include "easyvr/control/tabcontrol.h"
#include <pybind11/functional.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>

class python_control_binding
{
    private:
        template <typename value_type>
        static value_type get_value(pybind11::handle value)
        {
            if constexpr(std::is_same_v<value_type, easyvr::rectangle_t>)
            {
                return value.cast<python_rect>().get_value();
            }
            else if constexpr(std::is_same_v<value_type, easyvr::reference_object_t>)
            {
                return python_property_binding::get_reference(value);
            }
            else if constexpr(std::is_same_v<value_type, std::set<easyvr::reference_object_type_t>>)
            {
                easyvr::REQUIRE(pybind11::isinstance<pybind11::set>(value) || (PyFrozenSet_Check(value.ptr()) != 0), easyvr::error_key_t::property_type_mismatch);
                std::set<easyvr::reference_object_type_t> result;

                for(auto item : pybind11::reinterpret_borrow<pybind11::iterable>(value))
                {
                    result.insert(python_property_binding::get_reference(item).type);
                }

                return result;
            }
            else if constexpr(std::is_same_v<value_type, uint32_t>)
            {
                return pybind11::isinstance<easyvr::color_t>(value) ? value.cast<easyvr::color_t>().value : value.cast<uint32_t>();
            }
            else if constexpr(std::is_same_v<value_type, easyvr::tab_position_t>)
            {
                return python_property_binding::get_tab_position(value);
            }
            else
            {
                return value.cast<value_type>();
            }
        }

    public:
        template <typename native_type, typename class_type>
        static void bind_state(class_type &type)
        {
            type.def("get_property_container", [](native_type &self, pybind11::object destination)
            {
                auto result = destination.is_none() ? std::make_shared<easyvr::property_container>() : destination.template cast<std::shared_ptr<easyvr::property_container>>();
                self.get_property_container(*result);
                return result;
            },
            pybind11::arg("destination") = pybind11::none());

            type.def("set_property_container", [](native_type &self, const easyvr::property_container &value_list)
            {
                auto retained = pybind11::cast(&self, pybind11::return_value_policy::reference).template cast<std::shared_ptr<native_type>>();
                easyvr::property_container schema;
                retained->get_property_container(schema);
                self.set_property_container(python_property_binding::convert_property_container(value_list, schema));
            });
        }

        template <typename native_type, typename class_type>
        static void bind_property_table(class_type &type)
        {
            native_type::visit_property_table([&](std::u32string_view name, auto getter, auto setter)
            {
                if(name == U"item_list")
                {
                    return;
                }

                auto property_name = easyvr::convert_u32str_to_str(std::u32string(name));
                using value_type = std::remove_cvref_t<std::invoke_result_t<decltype(getter), const native_type &>>;
                auto read = [getter](native_type &self) -> pybind11::object
                {
                    if constexpr(std::is_same_v<value_type, easyvr::rectangle_t>)
                    {
                        auto owner = pybind11::cast(&self, pybind11::return_value_policy::reference).template cast<std::shared_ptr<easyvr::control>>();
                        return pybind11::cast(python_rect(owner));
                    }
                    else if constexpr(std::is_same_v<value_type, easyvr::reference_object_t>)
                    {
                        return python_property_binding::get_reference_value(std::invoke(getter, self));
                    }
                    else if constexpr(std::is_same_v<value_type, std::set<easyvr::reference_object_type_t>>)
                    {
                        return python_property_binding::encode_value(easyvr::property_value(std::invoke(getter, self)));
                    }
                    else
                    {
                        return pybind11::cast(std::invoke(getter, self), pybind11::return_value_policy::copy);
                    }
                };

                type.def(("get_" + property_name).c_str(), read);

                if constexpr(std::is_same_v<std::remove_cvref_t<decltype(setter)>, std::nullptr_t>)
                {
                    type.def_property_readonly(property_name.c_str(), read);
                }
                else
                {
                    auto write = [setter, property_name](native_type &self, pybind11::handle value)
                    {
                        std::shared_ptr<native_type> retained;

                        if(property_name == "visible")
                        {
                            retained = pybind11::cast(&self, pybind11::return_value_policy::reference).template cast<std::shared_ptr<native_type>>();
                        }

                        std::invoke(setter, self, get_value<value_type>(value));
                    };

                    type.def_property(property_name.c_str(), read, write);
                    type.def(("set_" + property_name).c_str(), write);
                }
            });
        }

        template <typename native_type, typename class_type, typename event_type>
        static void bind_event(class_type &type, const char *name, event_type native_type::*member)
        {
            type.def_property(name, [member, name](native_type &self)
            {
                return python_event_binding::get_event(self, name, self.*member);
            },

            [member](native_type &self, event_type &value)
            {
                easyvr::REQUIRE(&(self.*member) == &value, easyvr::error_key_t::property_type_mismatch);
            },
            pybind11::return_value_policy::reference_internal);
        }

        template <typename native_type, typename class_type>
        static void bind_render(class_type &type)
        {
            type.def("render", [](native_type &self, python_render_context &context)
            {
                self.render(context.get_native_context());
            });

            type.def("render_overlay", [](native_type &self, python_render_context &context)
            {
                self.render_overlay(context.get_native_context());
            });

            type.def("is_focusable", &native_type::is_focusable);
            type.def("get_content_top", &native_type::get_content_top);
        }
};