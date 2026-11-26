#pragma once

#include "engine_interface_api.h"
#include "easyvrui/common/value.h"
#include "easyvrui/event/event_container.h"
#include <json.hpp>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class text_engine;

namespace easyvrui
{
    using json = nlohmann::json;
    class input_provider;
    struct vec3_t;
    struct provider_info_t;
    class control_base;
    class control;
    class control_collection;
    class window;
    struct control_input_event_args_t;

    class binding_support
    {
        private:
            static text_engine &get_text_engine();

        public:
            ENGINE_INTERFACE_API static void process_input(control_base &source, control_input_event_args_t &event);
            ENGINE_INTERFACE_API static event_container<controller_event_args_t> &get_controller_input_event(control_base &source);
            ENGINE_INTERFACE_API static std::weak_ptr<uint8_t> get_control_dispatch_token(const control_base &source);
            ENGINE_INTERFACE_API static int32_t visit_owned_control(const control_base &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context);
            ENGINE_INTERFACE_API static int32_t visit_owned_control(const control_collection &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context);
            ENGINE_INTERFACE_API static rectangle_t get_input_rectangle(const control &source);
            ENGINE_INTERFACE_API static double get_content_top(const control &source);
            ENGINE_INTERFACE_API static void run_application(const std::u32string &name, const std::function<void()> &process_signal = {});
            ENGINE_INTERFACE_API static void run_input_provider(input_provider &provider, const std::function<void()> &process_signal);
            ENGINE_INTERFACE_API static void shutdown_application();
            ENGINE_INTERFACE_API static bool dispatch_input_message(const json &message);
            ENGINE_INTERFACE_API static void pump_message_list();
            ENGINE_INTERFACE_API static void send_input_event(input_provider &provider, json event);
            ENGINE_INTERFACE_API static json record_window(const window &source);
            ENGINE_INTERFACE_API static std::string encode_present_json(json window_list, uint64_t session_id, const std::string &token, uint64_t id);
            ENGINE_INTERFACE_API static double measure_text(const std::u32string &text, const font_t &font);
            ENGINE_INTERFACE_API static uint64_t get_text_index(const std::u32string &text, const font_t &font, double position);
            ENGINE_INTERFACE_API static std::vector<uint64_t> get_grapheme_boundary_list(const std::u32string &text);
            ENGINE_INTERFACE_API static vec3_t get_laser_position_offset();
            ENGINE_INTERFACE_API static void set_laser_position_offset(const vec3_t &value);
            ENGINE_INTERFACE_API static vec3_t get_laser_rotation_offset();
            ENGINE_INTERFACE_API static void set_laser_rotation_offset(const vec3_t &value);
            ENGINE_INTERFACE_API static bool reset_body_center();
            ENGINE_INTERFACE_API static std::vector<provider_info_t> get_input_provider_list();
            ENGINE_INTERFACE_API static bool start_input_provider(uint64_t id);
            ENGINE_INTERFACE_API static void select_input_provider(uint64_t id, std::function<void(const json &)> completion, bool default_provider);
    };
}