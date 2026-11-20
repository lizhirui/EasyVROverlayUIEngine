#pragma once

#include "engine_interface_api.h"
#include "easyvrui/serialization/wire_value.h"
#include "geometry/vec3.h"
#include "input/input_provider.h"
#include <cstdint>
#include <functional>
#include <vector>

namespace easyvrui
{
    class engine_configuration
    {
        public:
            engine_configuration() = default;
            ENGINE_INTERFACE_API static engine_configuration &get_current();
            ENGINE_INTERFACE_API vec3_t get_laser_position_offset() const;
            ENGINE_INTERFACE_API void set_laser_position_offset(const vec3_t &value);
            ENGINE_INTERFACE_API vec3_t get_laser_rotation_offset() const;
            ENGINE_INTERFACE_API void set_laser_rotation_offset(const vec3_t &value);
            ENGINE_INTERFACE_API bool reset_body_center();
            ENGINE_INTERFACE_API std::vector<provider_info_t> get_input_provider_list() const;
            ENGINE_INTERFACE_API bool start_input_provider(uint64_t id);
            ENGINE_INTERFACE_API void select_input_provider(uint64_t id, std::function<void(const json &)> completion = {}, bool default_provider = false);
    };
}