#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <memory>

namespace easyvr
{
    class control_base;

    class property_change_guard
    {
        private:
            control_base &owner;
            std::shared_ptr<control_base> retained_owner;
            int32_t exception_count;

        public:
            ENGINE_INTERFACE_API explicit property_change_guard(control_base &owner);
            ENGINE_INTERFACE_API ~property_change_guard() noexcept(false);
            property_change_guard(const property_change_guard &) = delete;
            property_change_guard &operator=(const property_change_guard &) = delete;
    };
}