#pragma once

#include "ui_runtime.h"
#include "easyvrui/serialization/wire_value.h"
#include "input/input_provider.h"
#include "client/connection.h"
#include "driver/process/console_control.h"
#include "driver/process/module_lifetime.h"
#include "common/keyboard_key.h"
#include "render/command_renderer.h"
#include "text_engine.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace easyvrui
{
    class button;
    class checkbox;
    class listbox;
    class label;

    class ui_runtime::implementation
    {
        public:
#if !defined(ENGINE_INTERFACE_STATIC)
            module_lifetime module_guard;

#endif

            struct controller_input_state_t
            {
                static constexpr int64_t JOYSTICK_NEUTRAL = 128;
                static constexpr int64_t JOYSTICK_MAXIMUM = 255;
                bool trigger = false;
                bool grip = false;
                uint64_t joystick_x = static_cast<uint64_t>(JOYSTICK_NEUTRAL);
                uint64_t joystick_y = static_cast<uint64_t>(JOYSTICK_NEUTRAL);
                bool wheel_managed = false;
                bool joystick_pressed = false;
                bool primary = false;
                bool secondary = false;

                bool operator==(const controller_input_state_t &) const = default;
            };

            struct surface_record_t
            {
                uint64_t revision = std::numeric_limits<uint64_t>::max();
                uint64_t failed_revision = std::numeric_limits<uint64_t>::max();
                bool active = false;
                bool blocked = false;
                bool blink = false;
                bool submitted = false;
                json metadata;
                json failed_metadata;
                std::vector<uint64_t> order;
                std::unordered_map<uint64_t, json> node_map;
            };

            struct pointer_scroll_state_t
            {
                uint64_t target = 0u;
                double remainder = 0.0;
                std::chrono::steady_clock::time_point updated;
            };

            struct window_rotation_state_t
            {
                quat_t orientation;
                vec3_t axis;
                vec3_t center;
                double angle = 0.0;
                std::optional<double> phase;
            };

            struct input_bar_state_t
            {
                std::shared_ptr<window> surface;
                std::shared_ptr<label> language;
                std::shared_ptr<label> ime;
                std::shared_ptr<button> select;
                std::vector<provider_info_t> provider_list;
                uint64_t owner = 0u;
                uint64_t control = 0u;
            };

            struct input_selector_state_t
            {
                std::shared_ptr<window> surface;
                std::shared_ptr<listbox> layout;
                std::shared_ptr<listbox> language;
                std::shared_ptr<listbox> ime;
                std::shared_ptr<label> error;
                std::shared_ptr<checkbox> default_ime;
                std::shared_ptr<button> confirm;
                std::shared_ptr<button> cancel;
                std::shared_ptr<button> refresh;
                std::vector<provider_info_t> provider_list;
                std::vector<u32string> language_list;
                u32string selected_language;
                std::unordered_map<u32string, uint64_t> language_ime_map;
                uint64_t control = 0u;
                uint64_t owner = 0u;
                uint64_t selection_anchor = 0u;
                uint64_t selection_active = 0u;
                std::vector<uint64_t> selection_list;
                size_t selection_index = 0u;
                uint64_t layout_id = 0u;
                uint64_t ime_id = 0u;
                uint64_t checkbox_ime_id = 0u;
                uint64_t default_provider_id = 0u;
                uint64_t provider_revision = 0u;
                bool opening = false;
                bool restore_input = false;
                bool pending = false;
                bool refreshing = false;
            };

            input_bar_state_t input_bar;
            std::optional<console_control> console_signal;
            input_selector_state_t input_selector;
            connection service;
            std::unordered_map<u32string, controller_input_state_t> controller_input_map;
            std::unordered_map<u32string, pointer_scroll_state_t> pointer_scroll_map;
            std::unordered_map<uint64_t, window_rotation_state_t> window_rotation_map;
            std::unique_ptr<::text_engine> text;
            std::unordered_map<uint64_t, surface_record_t> surface_map;
            bool present_inflight = false;
            bool flushing = false;
            bool initial_tracking_requested = false;
            std::deque<uint64_t> present_retry_list;
            json input_rectangle;
            uint64_t explicit_input_window = 0u;
            rectangle_t explicit_input_area;
            input_capability_t applied_input_capability;
            std::optional<keyboard_modifier_t> key_modifier;
            uint64_t menu_alt_window = 0u;
            bool menu_alt_candidate = false;
            bool physical_keyboard = false;
            uint64_t route_window = 0u;
            uint64_t dispatch_window = 0u;
            uint64_t loading_window = 0u;
            uint64_t activation_revision = 0u;
            bool pending_focus_select_global = false;
            std::unordered_map<uint64_t, uint64_t> window_focus_map;
            std::unordered_map<uint64_t, uint64_t> window_focus_revision_map;
            std::unordered_map<uint64_t, uint64_t> pending_window_focus_map;
            std::unordered_set<uint64_t> window_focus_barrier_set;
            std::vector<std::function<void(const json &)>> hide_callback_list;
            uint64_t next_input_show = 0u;
            std::unordered_map<uint64_t, std::function<void(const json &)>> input_show_callback_map;
            std::function<void(const json &)> provider_registration_callback;
    };
}