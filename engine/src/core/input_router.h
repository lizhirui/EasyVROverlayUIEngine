#pragma once

#include "common/value.h"
#include "common/keyboard_key.h"
#include "core/input_provider_manager.h"
#include "geometry/pose.h"
#include <chrono>
#include <cstdint>
#include <cstddef>
#include <deque>
#include <exception>
#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <source_location>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

class service_runtime;
struct window_surface_t;

class input_router
{
    private:
        struct pointer_state_t
        {
            uint64_t window = 0u;
            controller_button_state_t button;

            bool operator==(const pointer_state_t &other) const = default;
        };

        enum class task_type_t
        {
            control,
            input,
            recovery,
            system
        };

        enum class shortcut_type_t
        {
            ime,
            language
        };

        struct task_t
        {
            uint64_t session = 0u;
            std::function<void()> action;
            task_type_t type = task_type_t::control;
            std::shared_ptr<bool> lifetime;
        };

        static constexpr std::chrono::seconds DRAIN_TIMEOUT{10};
        static constexpr double INPUT_UI_DEPTH_OFFSET = 0.002;
        service_runtime &runtime;
        uint64_t current_window = 0u;
        uint64_t layout_session = 0u;
        uint64_t ime_session = 0u;
        bool physical = false;
        bool enable_virtual_keyboard = true;
        bool enable_ime = true;
        std::optional<shortcut_type_t> ime_shortcut_pending;
        bool ime_shortcut_cancelled = false;
        bool layout_alt_down = false;
        bool layout_alt_candidate = false;
        bool processing = false;
        bool finishing = false;
        bool invalidation_pending = false;
        bool selection_valid = true;
        bool old_window_valid = true;
        uint64_t task_session = 0u;
        bool stopping = false;
        bool draining = false;
        bool draining_layout = false;
        uint64_t waiting_session = 0u;
        uint64_t old_layout = 0u;
        uint64_t old_ime = 0u;
        std::shared_ptr<window_surface_t> old_window;
        json rectangle;
        std::chrono::steady_clock::time_point deadline;
        std::function<void()> completion;
        std::function<void()> state_response;
        std::list<task_t> task_queue;
        std::deque<std::list<task_t>::iterator> recovery_queue;
        std::deque<task_t> system_queue;
        std::unordered_map<uint64_t, std::pair<process_identity_t, std::function<void()>>> registration_map;
        std::deque<uint64_t> disabled_window_list;
        std::unordered_map<uint64_t, std::shared_ptr<bool>> session_lifetime_map;
        std::unordered_map<std::u32string, std::weak_ptr<json>> motion_cache;
        std::unordered_map<std::u32string, pointer_state_t> pointer_state_map;
        std::unordered_map<uint64_t, std::shared_ptr<bool>> pointer_lifetime_map;
        std::unordered_map<uint64_t, std::size_t> pending_selection_count_map;
        std::unordered_map<std::u32string, json> pressed_key_map;
        std::unordered_set<std::u32string> suppressed_key_set;
        friend class service_runtime;

        static std::chrono::steady_clock::time_point get_drain_deadline(std::chrono::steady_clock::time_point now);
        std::shared_ptr<bool> get_session_lifetime(uint64_t session) const;
        bool is_session_live(uint64_t session) const;
        json create_event(event_type_key_t type) const;
        void send_window_event(const std::shared_ptr<window_surface_t> &window, json event);
        void publish_state(bool include_provider_list = false);
        bool has_required_provider(uint64_t session, bool virtual_keyboard, bool ime) const;
        void refresh_route();
        void process_queue();
        void enqueue(uint64_t session, std::function<void()> action, task_type_t type = task_type_t::control, bool boundary = true);
        void finish_transition();
        void advance_drain();
        void begin_transition(std::function<void()> action);
        void change_window(uint64_t id);
        void finish_window_selection(uint64_t id);
        void restore_window();
        static bool is_ime_shortcut_modifier(keyboard_key_t key);
        std::optional<shortcut_type_t> process_ime_shortcut(json &event, event_type_key_t type);
        void route_key(json event);
        void send_failure(const std::function<void(const json &)> &respond, const std::exception &error, const std::source_location &location = std::source_location::current()) const;
        bool handle_operation(uint64_t session, const json &request, const std::function<void(const json &)> &respond, process_identity_t process, std::optional<operation_key_t> operation);

    public:
        explicit input_router(service_runtime &runtime);
        input_router(const input_router &) = delete;
        input_router &operator=(const input_router &) = delete;
        uint64_t get_current_window_id() const;
        bool is_physical_mode() const;
        bool has_input_area(uint64_t session) const;
        bool is_active_provider(uint64_t session) const;
        bool is_input_ui_surface_active(const window_surface_t &surface) const;
        std::optional<pose_t> get_reference_pose(const window_surface_t &surface) const;
        bool handle_request(uint64_t session, const json &request, const std::function<void(const json &)> &respond, process_identity_t process);
        void forward_provider_event(uint64_t session, const json &event);
        bool prepare_activation(provider_role_key_t role, uint64_t previous, uint64_t next);
        void handle_provider_changed();
        void select_window(uint64_t id);
        void invalidate_window(uint64_t id);
        void cancel_pointer(uint64_t id);
        void deliver_pointer(uint64_t id, const json &event);
        void set_physical_mode(bool enabled);
        void switch_ime();
        void switch_language();
        void release_key_state(const std::u32string &key);
        void reset_keyboard_state();
        void handle_key(const std::u32string &key, bool down, bool shift, bool ctrl, const std::u32string &text, bool alt, bool meta, bool alt_tap = false);
        void update(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void disconnect(uint64_t session);
        void shutdown();
};