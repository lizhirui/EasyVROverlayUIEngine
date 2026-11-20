#pragma once

#include "python_rect.h"
#include <json.hpp>
#include "python_property_binding.h"
#include "easyvrui/common/error.h"
#include "easyvrui/control/control_base.h"
#include "easyvrui/control/reference_object.h"
#include "easyvrui/render/render_context.h"
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <type_traits>
#include <typeinfo>
#include <utility>

class python_override_support
{
    private:
        enum class override_state_t : int8_t
        {
            unknown,
            native,
            derived
        };

        mutable std::atomic<override_state_t> override_state = override_state_t::unknown;

        class override_scope
        {
            private:
                std::optional<pybind11::gil_scoped_acquire> gil;
                pybind11::function callback;

            public:
                template <typename owner_type>
                override_scope(const python_override_support &support, const owner_type *owner, const char *name)
                {
                    auto state = support.override_state.load(std::memory_order_acquire);

                    if(state == override_state_t::native)
                    {
                        return;
                    }

                    gil.emplace();

                    if(state == override_state_t::unknown)
                    {
                        auto *information = pybind11::detail::get_type_info(typeid(owner_type));

                        if(information == nullptr)
                        {
                            return;
                        }

                        auto self = pybind11::detail::get_object_handle(owner, information);

                        if(!self)
                        {
                            return;
                        }

                        state = (Py_TYPE(self.ptr()) == information->type) ? override_state_t::native : override_state_t::derived;
                        support.override_state.store(state, std::memory_order_release);
                    }

                    if(state == override_state_t::derived)
                    {
                        callback = pybind11::get_override(owner, name);
                    }
                }

                ~override_scope();
                override_scope(const override_scope &) = delete;
                override_scope &operator=(const override_scope &) = delete;
                const pybind11::function &get_callback() const;
        };

    protected:
        template <typename owner_type>
        override_scope get_override_scope(const owner_type *owner, const char *name) const
        {
            return override_scope(*this, owner, name);
        }

        template <typename owner_type>
        static void retain_override_result(const owner_type &owner, const char *name, pybind11::handle value)
        {
            auto self = pybind11::cast(&owner, pybind11::return_value_policy::reference);

            if(!pybind11::hasattr(self, "_native_override_owner_cache"))
            {
                self.attr("_native_override_owner_cache") = pybind11::dict();
            }

            auto cache = self.attr("_native_override_owner_cache").template cast<pybind11::dict>();
            cache[pybind11::str(name)] = value;
        }

        template <typename value_type>
        static pybind11::object convert_override_argument(value_type &&value)
        {
            using type = std::remove_cvref_t<value_type>;

            if constexpr(std::is_same_v<type, easyvrui::rectangle_t>)
            {
                return pybind11::cast(python_rect(value));
            }
            else if constexpr(std::is_same_v<type, nlohmann::json>)
            {
                return python_property_binding::convert_from_json(value);
            }
            else if constexpr(std::is_same_v<type, easyvrui::reference_object_t>)
            {
                return python_property_binding::get_reference_value(value);
            }
            else if constexpr(std::is_same_v<type, std::set<easyvrui::reference_object_type_t>>)
            {
                return python_property_binding::encode_value(python_property_value_t(value));
            }
            else if constexpr(std::is_base_of_v<easyvrui::control_base, type>)
            {
                return pybind11::cast(&value, pybind11::return_value_policy::reference);
            }
            else
            {
                return pybind11::cast(std::forward<value_type>(value), pybind11::return_value_policy::reference);
            }
        }

        template <typename value_type>
        static std::remove_cvref_t<value_type> convert_override_value(pybind11::handle value)
        {
            using type = std::remove_cvref_t<value_type>;

            if constexpr(std::is_same_v<type, easyvrui::rectangle_t>)
            {
                return value.cast<python_rect>().get_value();
            }
            else if constexpr(std::is_same_v<type, std::optional<easyvrui::rectangle_t>>)
            {
                return value.is_none() ? std::nullopt : std::optional<easyvrui::rectangle_t>{value.cast<python_rect>().get_value()};
            }
            else if constexpr(std::is_same_v<type, nlohmann::json>)
            {
                return python_property_binding::convert_to_json(value);
            }
            else if constexpr(std::is_same_v<type, easyvrui::reference_object_t>)
            {
                return python_property_binding::get_reference(value);
            }
            else if constexpr(std::is_same_v<type, std::set<easyvrui::reference_object_type_t>>)
            {
                std::set<easyvrui::reference_object_type_t> result;

                for(auto entry : pybind11::reinterpret_borrow<pybind11::iterable>(value))
                {
                    result.insert(python_property_binding::get_reference(entry).type);
                }

                return result;
            }
            else
            {
                return value.cast<type>();
            }
        }
};