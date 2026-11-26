#pragma once

#include "engine_interface_api.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/common/value.h"
#include "easyvrui/dialog/dialog_result.h"
#include "event/event_container.h"
#include "geometry/pose.h"
#include <cstddef>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <type_traits>
#include <utility>
#include <vector>

class text_engine;

namespace easyvrui
{
    using std::function;
    using std::optional;
    using std::shared_ptr;
    using std::u32string;
    using std::unordered_map;
    using std::vector;
    class dialog_context;
    class control_base;
    class control;
    class container_control;
    class combobox;
    class datetime_selector;
    class item_control;
    class window;
    class menubar;
    class screen;
    struct provider_info_t;
    enum class reference_object_t;

    enum class interaction_target_t
    {
        surface,
        control,
        close_button,
        tracking_button,
        tracking_option,
        move,
        rotate,
        resize,
        scale,
        curvature_adjust
    };

    struct ray_hit_t
    {
        uint64_t window = 0u;
        uint64_t control = 0u;
        double distance = 0.0;
        double left = 0.0;
        double top = 0.0;
        interaction_target_t target = interaction_target_t::surface;
        bool blocked = false;
        optional<reference_object_t> tracking_mode;
        optional<size_t> rotation_handle;
    };

    struct capture_state_t
    {
        struct resize_state_t
        {
            rectangle_t rectangle;
            rectangle_t surface;
            pose_t anchor;
            vec3_t point;
        };

        uint64_t window = 0u;
        uint64_t control = 0u;
        interaction_target_t target = interaction_target_t::surface;
        pose_t plane;
        pose_t grip;
        vec3_t point;
        double physical_width = 0.0;
        double distance = 0.0;
        uint64_t text_anchor = 0u;
        bool text_selection = false;
        bool scrollbar_drag = false;
        bool backside = false;
        double curvature = 0.0;
        optional<reference_object_t> tracking_mode;
        optional<size_t> rotation_handle;
        optional<resize_state_t> resize;
        std::chrono::steady_clock::time_point pressed_at{};
        bool curvature_changed = false;
    };

    struct pointer_state_t
    {
        bool down = false;
        bool release_required = false;
        bool grip_down = false;
        bool grip_release_required = false;
        uint64_t last_curvature_window = 0u;
        std::chrono::steady_clock::time_point last_curvature_release{};
        vec3_t origin;
        vec3_t direction{0.0, 0.0, -1.0};
        quat_t rotation;
        optional<ray_hit_t> hover;
        uint64_t entered_control = 0u;
        optional<capture_state_t> capture;
        uint64_t capture_generation = 0u;
    };

    class connection;

    class ui_runtime
    {
        private:
            friend class text_editor;
            friend class dialog_context;
            friend class control_base;
            friend class window;
            friend class menubar;
            friend class datetime_selector;

            struct object_record_t
            {
                uint64_t id = 0u;
                uint64_t revision = 0u;
                uint64_t visibility_generation = 0u;
                bool close_committing = false;
            };

            static constexpr int64_t NO_ITEM_INDEX = -1;
            static constexpr uint64_t MINIMUM_VISIBLE_ROW_COUNT = 1u;
            static constexpr int64_t CARET_BLINK_INTERVAL_MILLISECOND = 500;
            static constexpr int64_t IDLE_WAKE_INTERVAL_MILLISECOND = 100;
            static constexpr int64_t JOYSTICK_SCROLL_DEAD_ZONE = 16;
            static constexpr double JOYSTICK_SCROLL_MAXIMUM_SPEED = 720.0;
            static constexpr double JOYSTICK_SCROLL_MAXIMUM_ELAPSED = 0.1;
            static constexpr int64_t JOYSTICK_SCROLL_INTERVAL_MILLISECOND = 16;
            static constexpr double ROTATION_HANDLE_MINIMUM_SEPARATION = 0.02;
            static constexpr double CURVATURE_DRAG_SENSITIVITY = 4.0;
            static constexpr double MAXIMUM_HANDLE_ARC_DEGREE = 160.0;
            static constexpr double MINIMUM_RESIZE_PHYSICAL_WIDTH = 0.1;
            static constexpr double STARTUP_WINDOW_DISTANCE = 1.2;
            static constexpr double STARTUP_DEPTH_OFFSET = 0.02;
            static constexpr double JOYSTICK_CURVATURE_ARC_MAXIMUM_SPEED = 2.0;
            static constexpr double JOYSTICK_PHYSICAL_SCALE_MAXIMUM_FACTOR_PER_SECOND = 2.25;
            static constexpr std::chrono::milliseconds CURVATURE_DOUBLE_CLICK_INTERVAL{500};
            inline static const u32string WORLD_FRAME_NAME = U"world";
            inline static const u32string HEAD_FRAME_NAME = U"head";
            inline static const u32string BODY_FRAME_NAME = U"body";
            inline static const u32string LEFT_HAND_NAME = U"left";
            inline static const u32string RIGHT_HAND_NAME = U"right";
            using reply = function<void(const json &)>;

            struct input_capability_t
            {
                bool virtual_keyboard = false;
                bool ime = false;

                bool operator==(const input_capability_t &other) const = default;
            };

            static constexpr uint64_t FIRST_OBJECT_ID = 1u;
            class implementation;
            std::shared_ptr<uint8_t> lifetime = std::make_shared<uint8_t>(uint8_t{});
            std::unique_ptr<implementation> state;
            unordered_map<uint64_t, optional<pose_t>> reference_pose_map;
            uint64_t input_control = 0u;
            uint64_t input_window = 0u;
            bool input_ui_open = false;
            bool input_ui_requested = false;
            bool input_show_pending = false;
            bool input_hide_pending = false;
            optional<uint64_t> pending_focus;
            bool focus_barrier = false;
            bool component_session = false;
            bool component_registration_pending = false;
            bool has_tracking = false;
            uint64_t next_id = FIRST_OBJECT_ID;
            unordered_map<const control_base *, object_record_t> object_record_map;
            friend class screen;

            static uint64_t get_coordinate_sum(uint64_t first, uint64_t second);
            static bool is_point_in_rectangle(const rectangle_t &rectangle, double left, double top);
            rectangle_t get_datetime_popup_rectangle(const datetime_selector &item) const;
            rectangle_t get_input_area_rectangle(const control &item) const;
            static bool can_open_input_ui(const control *item);
            static input_capability_t get_input_capability(const control *item);
            void send_input_ui(window &item, const rectangle_t &rectangle, input_capability_t capability, reply completion, bool explicit_request = false);
            void request_input_hide(reply completion);
            void sync_input_ui(const screen &item);
            uint64_t get_visible_row_count(const item_control &item) const;
            bool begin_scrollbar_drag(control &item, double left, double top);
            void update_scrollbar_drag(control &item, double left, double top);
            void end_scrollbar_drag(control &item);
            double get_pointer_scroll_speed(const u32string &hand) const;
            double get_pointer_handle_speed(const u32string &hand) const;
            static double get_maximum_handle_curvature(double physical_width);
            void set_window_physical_width(window &item, double physical_width);
            void update_window_size(window &item, const capture_state_t &capture, const pose_t &reference, const vec3_t &point);
            void update_pointer_handle(const u32string &hand, double amount);
            shared_ptr<control> get_pointer_scroll_target(const u32string &hand, double speed) const;
            bool get_has_pointer_scroll() const;
            void update_pointer_scroll(double elapsed);
            void rebase_window_grab(window &item, const u32string &hand);
            void update_window_grab(window &item, const u32string &hand);
            static optional<double> calculate_window_rotation_phase(vec3_t span, vec3_t axis);
            void update_window_rotation(window &item, const u32string &hand);
            void finish_window_rotation(window &item, const u32string &hand, bool cancelled);
            static optional<vec3_t> intersect_plane(const pose_t &plane, vec3_t origin, vec3_t direction);
            object_record_t &get_record(const control_base &item);
            const object_record_t &get_record(const control_base &item) const;
            bool is_attached(const container_control &parent, const control &child) const;
            void append_descendant_list(const container_control &parent, vector<control *> &result) const;
            void clear_hover(const u32string &hand);
            void cancel_title_interaction(window &item);
            void cancel_window_gesture(window &item, interaction_target_t target);
            static bool is_window_gesture(interaction_target_t target);
            void change_transform(window &item, const pose_t &local, const u32string &reason);
            void apply_startup_result(const json &value);
            optional<pose_t> get_startup_center(const window &item, const pose_t &head) const;
            bool apply_startup_position(window &item);
            void dispose(shared_ptr<control_base> item);
            ::text_engine &get_text_engine();
            std::pair<uint64_t, bool> get_text_hit(const control &item, double x, double y) const;
            void change_text_selection(control &item, uint64_t anchor, uint64_t active_position, bool at_wrapped_end = false);
            void move_tab_focus(bool reverse);
            void dispatch_message(const json &message);
            void finish_input_hide(const json &response);
            uint64_t get_input_focus() const;
            uint64_t get_input_window() const;
            uint64_t get_menu_alt_window() const;
            void set_menu_alt_window(uint64_t id);
            void apply_window_focus(uint64_t window, uint64_t id, bool select_global);
            shared_ptr<window> get_blocking_dialog(const window &item) const;
            void refresh_focus_visual();
            void apply_focus(uint64_t id);
            void set_window_focus(uint64_t window, uint64_t id);
            void reset_input_session(const json &error);
            static u32string get_input_language_name(const u32string &code);
            bool is_input_bar_available() const;
            void release_input_bar(bool clear_provider_list = false);
            void show_input_selector();
            void refresh_input_selector_list();
            void refresh_input_selector();
            u32string get_input_selector_error(const json &error) const;
            void show_input_selector_error(const u32string &message);
            void set_input_selector_pending(bool value);
            void confirm_input_selector_list(const vector<provider_info_t> &current_provider_list);
            void confirm_input_selector();
            void select_input_provider();
            void finish_input_selector();
            void sync_input_selector();
            void sync_input_bar();
            void update_input_bar_provider_list(const json &provider_list);

        public:
            function<double(const u32string &, const font_t &)> measure;
            function<uint64_t(const u32string &, const font_t &, double)> text_hit_test;
            function<optional<u32string>()> get_clipboard;
            function<bool(const u32string &)> set_clipboard;
            unordered_map<uint64_t, shared_ptr<control_base>> object_map;
            vector<uint64_t> window_list;
            unordered_map<u32string, optional<pose_t>> frame_map;
            unordered_map<u32string, pointer_state_t> pointer_map;
            uint64_t focus = 0u;
            uint64_t active = 0u;
            bool stopped = false;
            pose_t world_origin;

            ENGINE_INTERFACE_API ui_runtime();
            ENGINE_INTERFACE_API ~ui_runtime();
            ENGINE_INTERFACE_API static ui_runtime &get_current();
            ENGINE_INTERFACE_API connection &get_connection();
            ENGINE_INTERFACE_API void set_session_name(const u32string &session_name);
            ENGINE_INTERFACE_API const u32string &get_session_name() const;
            ENGINE_INTERFACE_API void register_control(control_base &item);
            ENGINE_INTERFACE_API void unregister_control(control_base &item);
            ENGINE_INTERFACE_API void register_window(window &item);
            ENGINE_INTERFACE_API void clear_reference_pose(window &item);
            ENGINE_INTERFACE_API void process_message(const json &message);
            ENGINE_INTERFACE_API void pump_message_list();
            ENGINE_INTERFACE_API void wait_for_activity(optional<std::chrono::steady_clock::time_point> deadline = std::nullopt);
            ENGINE_INTERFACE_API void flush_window_list();
            ENGINE_INTERFACE_API void finish_run();
            ENGINE_INTERFACE_API bool get_has_window() const;
            ENGINE_INTERFACE_API void sync_input_ui();
            ENGINE_INTERFACE_API void show_input_ui(window &item, const rectangle_t &rectangle, reply completion = {});
            ENGINE_INTERFACE_API void hide_input_ui(reply completion = {});
            ENGINE_INTERFACE_API void prepare_provider_registration(reply completion);
            ENGINE_INTERFACE_API void complete_provider_registration(bool success);
            ENGINE_INTERFACE_API bool get_component_session() const;
            ENGINE_INTERFACE_API void send_request(json request);
            ENGINE_INTERFACE_API dialog_result_t show_dialog(window &item, window *owner);
            void begin_dialog(window &item, window *owner);
            ENGINE_INTERFACE_API shared_ptr<window> get_window_by_id(uint64_t id) const;
            ENGINE_INTERFACE_API shared_ptr<control> get_widget(uint64_t id) const;
            ENGINE_INTERFACE_API shared_ptr<container_control> get_container(uint64_t id) const;
            ENGINE_INTERFACE_API void destroy(shared_ptr<control_base> item);
            ENGINE_INTERFACE_API void detach_control(control &item);
            ENGINE_INTERFACE_API uint64_t get_id(const control_base &item) const;
            ENGINE_INTERFACE_API shared_ptr<window> get_owning_window(const control_base &item) const;
            ENGINE_INTERFACE_API uint64_t get_parent(const control_base &item) const;
            ENGINE_INTERFACE_API uint64_t get_revision(const control_base &item) const;
            ENGINE_INTERFACE_API bool is_disposed(const control_base &item) const;
            ENGINE_INTERFACE_API bool is_internal(const window &item) const;
            ENGINE_INTERFACE_API bool is_closed(const window &item) const;
            ENGINE_INTERFACE_API bool is_loaded(const window &item) const;
            ENGINE_INTERFACE_API bool is_expanded(const combobox &item) const;
            ENGINE_INTERFACE_API void set_internal(window &item, bool value);
            ENGINE_INTERFACE_API void notify_changed(control_base &item);
            control_input_event_args_t dispatch_input(control_base &item, control_input_type_t type, const json &data);

            template <typename argument_type>
            bool emit_event(control_base &item, control_input_type_t type, event_container<argument_type> &handler, const json &data = json::object())
            {
                auto input = dispatch_input(item, type, data);
                argument_type event;

                if constexpr(std::is_same_v<argument_type, pointer_event_args_t>)
                {
                    event = {{}, input.hand, input.left, input.top, input.x, input.y, input.captured, input.cancelled, input.handled, input.has_position, input.has_local_position, input.shift, input.ctrl, input.alt, input.meta};
                }
                else if constexpr(std::is_same_v<argument_type, key_event_args_t>)
                {
                    event = {{}, input.key, input.shift, input.ctrl, input.alt, input.meta, input.handled};
                }
                else if constexpr(std::is_same_v<argument_type, text_input_event_args_t>)
                {
                    event = {{}, input.text, input.handled};
                }
                else if constexpr(std::is_same_v<argument_type, scroll_event_args_t>)
                {
                    double delta = static_cast<double>(input.steps);
                    event = {{}, input.hand, input.horizontal ? delta : 0.0, input.horizontal ? 0.0 : delta, input.handled};
                }
                else if constexpr(std::is_same_v<argument_type, interaction_end_event_args_t>)
                {
                    event.cancelled = input.cancelled;
                }
                else if constexpr(std::is_same_v<argument_type, render_error_event_args_t>)
                {
                    event.message = data.value("message", std::string{});
                }
                else if constexpr(std::is_same_v<argument_type, controller_event_args_t>)
                {
                    event = {{}, input.hand, data.value("trigger", false), data.value("grip", false), data.value("joystick_x", uint8_t{128u}), data.value("joystick_y", uint8_t{128u}), data.value("joystick_pressed", false), data.value("primary", false), data.value("secondary", false)};
                }

                handler.call(item, event);

                if constexpr(std::is_same_v<argument_type, cancel_event_args_t>)
                {
                    return event.cancel;
                }
                else if constexpr(requires{event.handled;})
                {
                    return event.handled;
                }
                else
                {
                    return input.handled;
                }
            }

            ENGINE_INTERFACE_API void show(window &item, bool visible = true);
            ENGINE_INTERFACE_API void finish_dialog(window &item, dialog_result_t result);
            ENGINE_INTERFACE_API optional<pose_t> get_reference(const window &item) const;
            ENGINE_INTERFACE_API optional<pose_t> get_anchor(const window &item) const;
            ENGINE_INTERFACE_API optional<pose_t> get_world_pose(const window &item) const;
            ENGINE_INTERFACE_API bool is_blocked(const window &item) const;
            ENGINE_INTERFACE_API bool is_interactable(const window &item) const;
            ENGINE_INTERFACE_API bool is_interactable(const control &item) const;
            ENGINE_INTERFACE_API bool is_focused(const control &item) const;
            ENGINE_INTERFACE_API bool is_eligible(const window &item, const u32string &hand) const;
            ENGINE_INTERFACE_API rectangle_t get_absolute_rect(const control &item) const;
            ENGINE_INTERFACE_API vector<control *> get_descendant_list(const window &item) const;
            ENGINE_INTERFACE_API void activate(uint64_t id);
            ENGINE_INTERFACE_API void set_focus(uint64_t id);
            ENGINE_INTERFACE_API void handle_key_up(const u32string &key, bool shift, bool ctrl, bool alt = false, bool meta = false, bool alt_tap = true);
            ENGINE_INTERFACE_API void replace_selection(control &item, const u32string &text);
            ENGINE_INTERFACE_API void input_text(const u32string &text);
            ENGINE_INTERFACE_API void select(control &item, uint64_t start, uint64_t length);
            ENGINE_INTERFACE_API rectangle_t get_popup_rectangle(const item_control &item) const;
            ENGINE_INTERFACE_API int64_t get_item_at(const item_control &item, double x, double y) const;
            ENGINE_INTERFACE_API void hide(window &item);
            ENGINE_INTERFACE_API void close(shared_ptr<window> item, dialog_result_t result, const u32string &reason, bool force, reply respond = {});
            ENGINE_INTERFACE_API void reparent(window &item, reference_object_t reference_object, bool keep_world);
            ENGINE_INTERFACE_API void cancel_window(uint64_t id, bool preserve_focus = false);
            ENGINE_INTERFACE_API void cancel_control(uint64_t id);
            void cancel_control(uint64_t id, uint64_t former_window);
            ENGINE_INTERFACE_API void release(const u32string &hand, bool cancelled);
            ENGINE_INTERFACE_API void activate_control(uint64_t id, const u32string &pointer, double left, double top);
            ENGINE_INTERFACE_API void tick(double elapsed);
            ENGINE_INTERFACE_API void shutdown();
            ENGINE_INTERFACE_API ray_hit_t get_target_at(const window &item, double left, double top) const;
            ENGINE_INTERFACE_API void handle_pointer_lost(const u32string &hand);
            ENGINE_INTERFACE_API void handle_pointer_scroll(const u32string &hand, int32_t step_count);
            ENGINE_INTERFACE_API void handle_key_input(const u32string &key, bool shift = false, bool ctrl = false, const u32string &text = U"", bool alt = false, bool meta = false);
            ENGINE_INTERFACE_API uint64_t get_text_index(const control &item, double x, double y) const;
            ENGINE_INTERFACE_API void update_pointer(const u32string &hand, vec3_t origin, vec3_t direction, bool down, quat_t rotation, const optional<ray_hit_t> &hit, bool grip_down = false);
    };
}