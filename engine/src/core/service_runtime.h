#pragma once

#include "laser_pointer_filter.h"
#include "common/protocol_key.h"
#include "core/input_provider_manager.h"
#include "common/value.h"
#include "geometry/pose.h"
#include "render/command/drawing_command.h"
#include <cstdint>
#include <chrono>
#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

enum class surface_startup_position_t
{
    none,
    center
};

struct window_surface_t
{
    uint64_t id = 0u;
    uint64_t session = 0u;
    uint64_t local_id = 0u;
    uint64_t revision = 0u;
    uint64_t width = 1u;
    uint64_t height = 1u;
    double physical_scale = 1.0;
    double curvature = 0.0;
    bool visible = true;
    bool enabled = true;
    bool auxiliary = false;
    surface_startup_position_t startup_position = surface_startup_position_t::none;
    uint64_t startup_owner = 0u;
    bool startup_position_applied = false;
    std::u32string name;
    std::u32string title;
    reference_type_key_t reference = reference_type_key_t::world;
    vec3_t position;
    vec3_t rotation;
    std::vector<uint64_t> order;
    std::unordered_map<uint64_t, std::shared_ptr<const drawing_command_list>> node_map;
};

struct surface_hit_t
{
    struct anchor_t
    {
        double fraction;
        double offset;
    };

    uint64_t window = 0u;
    double distance = 0.0;
    double left = 0.0;
    double top = 0.0;
    std::optional<anchor_t> anchor_x;
    std::optional<anchor_t> anchor_y;
};

struct surface_pointer_t
{
    laser_pointer_filter filter;
    bool pinned = false;
    vec3_t pinned_origin;
    quat_t pinned_rotation;
    controller_input_t controller;
    bool needs_release = true;
    bool grip_needs_release = true;
    vec3_t origin;
    vec3_t direction{0.0, 0.0, -1.0};
    quat_t rotation;
    std::optional<surface_hit_t> hover;
    std::optional<surface_hit_t> capture;
    bool capture_lock_position = false;
    std::optional<surface_hit_t> beam_target;
    json previous;
};

struct surface_frame_t
{
    std::shared_ptr<const window_surface_t> surface;
    pose_t transform;
    double physical_width = 1.0;
};

struct service_frame_t
{
    std::vector<surface_frame_t> window_list;
    std::unordered_map<std::u32string, surface_pointer_t> pointer_map;
    std::optional<pose_t> head;
    std::optional<pose_t> world_origin_marker;
};

class input_router;
struct desktop_keyboard_command_t;

class service_runtime
{
    private:
        static constexpr double BEAM_MARGIN_LOGICAL_PIXEL = 64.0;
        static constexpr double STARTUP_DEPTH_SEPARATION = 0.02;
        static constexpr double STARTUP_PARALLEL_ANGLE_DEGREE = 5.0;
        static constexpr char32_t LEFT_REFERENCE[] = U"left";
        static constexpr char32_t BODY_REFERENCE[] = U"body";
        static constexpr char32_t RIGHT_REFERENCE[] = U"right";
        static constexpr char32_t HEAD_REFERENCE[] = U"head";
        std::unique_ptr<input_router> input;
        uint64_t next_id = 1u;
        std::unordered_map<uint64_t, std::unordered_map<uint64_t, uint64_t>> session_map;
        std::unordered_map<uint64_t, std::map<uint64_t, uint64_t>> closed_range_map;
        std::unordered_map<uint64_t, std::shared_ptr<window_surface_t>> surface_map;
        std::unordered_map<uint64_t, json> tracking_message_cache;
        std::unordered_map<std::u32string, controller_input_t> global_controller_map;
        std::unordered_map<uint64_t, std::chrono::steady_clock::time_point> hidden_tracking_next_map;
        static constexpr auto HIDDEN_TRACKING_INTERVAL = std::chrono::milliseconds(100);
        static constexpr auto KEYBOARD_RELEASE_INTERVAL = std::chrono::milliseconds(100);
        static constexpr std::chrono::seconds WORLD_MARKER_DURATION{15};
        std::optional<quat_t> body_reference_rotation;
        std::optional<pose_t> world_head_reference;
        std::chrono::steady_clock::time_point world_marker_deadline{};
        bool tracking_suspended = false;
        uint64_t keyboard_window = 0u;
        uint64_t keyboard_screen = 0u;
        std::chrono::steady_clock::time_point next_keyboard_release{};
        uint64_t pointer_window = 0u;
        uint64_t pointer_screen = 0u;
        size_t pointer_press_count = 0u;
        bool pointer_release_pending = false;

        uint64_t find_surface(uint64_t session, uint64_t local_id) const;
        void record_closed_window(uint64_t session, uint64_t id);
        bool is_closed_window(uint64_t session, uint64_t id) const;
        double get_physical_width(const window_surface_t &surface) const;
        vec3_t get_surface_local_point(const window_surface_t &surface, double physical_width, double left, double top) const;
        std::optional<pose_t> resolve_pose(const window_surface_t &surface, std::unordered_map<uint64_t, std::optional<pose_t>> &pose_cache) const;
        std::optional<pose_t> get_center_pose(const window_surface_t &surface, std::unordered_map<uint64_t, std::optional<pose_t>> &pose_cache) const;
        bool is_eligible(const window_surface_t &surface, const std::u32string &hand, std::unordered_map<uint64_t, bool> &eligibility_cache) const;
        std::optional<surface_hit_t> intersect(const window_surface_t &surface, vec3_t origin, vec3_t direction, bool outside, std::unordered_map<uint64_t, std::optional<pose_t>> &pose_cache) const;
        std::optional<surface_hit_t> find_pointer_hit(const std::u32string &hand, vec3_t origin, vec3_t direction, std::unordered_map<uint64_t, std::optional<pose_t>> &pose_cache, std::unordered_map<uint64_t, bool> &eligibility_cache, std::optional<surface_hit_t> *beam_target) const;
        void release_surface_pointer(uint64_t id);
        bool release_screen_keyboard(uint64_t id, bool return_on_submit = false);
        bool release_screen_pointer(uint64_t id);
        void close_surface(uint64_t id);
        void arrange_startup_surface(window_surface_t &surface, const std::unordered_map<uint64_t, std::shared_ptr<window_surface_t>> &pending_map);
        json present(uint64_t session, const json &request);
        json dispatch(uint64_t session, const json &request, process_identity_t process, std::optional<operation_key_t> operation);
        friend class input_router;

    public:
        static constexpr vec3_t BODY_HEAD_TO_NECK_OFFSET{0.0, -0.075, 0.08};
        static constexpr double DEFAULT_WORLD_DISTANCE = 1.2;
        static constexpr double LOGICAL_PIXELS_PER_METER = 1000.0;
        input_provider_manager provider;
        std::function<void(uint64_t, const json &)> send;
        std::function<bool(uint64_t, const json &)> try_send;
        std::function<void(const json &)> broadcast_event;
        std::function<std::optional<std::u32string>()> get_clipboard;
        std::function<void(const std::function<void(const json &)> &)> read_clipboard_async;
        std::function<bool(const std::u32string &)> set_clipboard;
        std::function<bool(uint64_t, double, double, std::string_view, int64_t, bool)> inject_screen_pointer;
        std::function<std::optional<bool>(uint64_t)> confirm_screen_pointer_release;
        std::function<bool(uint64_t, const desktop_keyboard_command_t &, std::string_view)> inject_screen_keyboard;
        std::function<std::optional<bool>(uint64_t)> confirm_screen_keyboard_release;
        std::function<nlohmann::json(uint64_t, process_identity_t)> list_application;
        std::function<bool(uint64_t, process_identity_t, uint64_t)> terminate_application;
        std::function<bool(uint64_t, process_identity_t, uint64_t, uint64_t)> close_application_window;
        std::vector<uint64_t> window_list;
        std::unordered_map<std::u32string, std::optional<pose_t>> frame_map;
        std::unordered_map<std::u32string, surface_pointer_t> pointer_map;
        pose_t world_origin;
        bool calibrated = false;
        vec3_t laser_position_offset;
        vec3_t laser_rotation_offset;

        service_runtime();
        ~service_runtime();
        service_runtime(const service_runtime &) = delete;
        service_runtime &operator=(const service_runtime &) = delete;
        std::optional<pose_t> get_body_pose() const;
        bool reset_body_center();
        bool initialize_world_origin();
        bool reset_world_origin();
        void update_head_pose(const std::optional<pose_t> &value);
        void suspend_tracking();
        std::shared_ptr<window_surface_t> get_surface_by_id(uint64_t id) const;
        nlohmann::json get_session_window_list(uint64_t session) const;
        std::optional<pose_t> get_world_pose(const window_surface_t &surface) const;
        void execute(uint64_t session, const json &request, std::function<void(const json &)> respond, process_identity_t process = {});
        void disconnect(uint64_t session);
        void shutdown();
        service_frame_t get_frame_snapshot(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now()) const;
        void publish_tracking(uint64_t force_session = 0u);
        void subscribe_tracking(uint64_t session);
        void update_global_pointer(const std::u32string &hand, const controller_input_t &controller, std::chrono::system_clock::time_point now = std::chrono::system_clock::now());
        void handle_pointer_lost(const std::u32string &hand);
        void update_pointer(const std::u32string &hand, vec3_t origin, vec3_t direction, const controller_input_t &controller, quat_t rotation, std::optional<std::chrono::steady_clock::time_point> sampled = {});
        bool is_pointer_interacting(const std::u32string &hand, vec3_t origin, vec3_t direction) const;
        uint64_t get_current_window_id() const;
        void select_window(uint64_t id);
        bool is_physical_mode() const;
        void update_input();
        void set_physical_mode(bool enabled);
        void switch_ime();
        void switch_language();
        void release_key_state(const std::u32string &key);
        void reset_keyboard_state();
        void handle_key_input(const std::u32string &key, bool shift, bool ctrl, const std::u32string &text, bool alt, bool meta);
        void handle_key_up(const std::u32string &key, bool shift, bool ctrl, bool alt, bool meta, bool alt_tap = false);
        void report_render_error(const window_surface_t &surface, const std::exception &error);
        void report_screen_state(const window_surface_t &surface, uint64_t screen_id, bool available, size_t width, size_t height, double capture_frame_rate, double render_frame_rate);
};