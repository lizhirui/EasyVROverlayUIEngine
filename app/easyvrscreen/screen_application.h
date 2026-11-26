#pragma once

#include "driver/display/display_monitor.h"
#include "screen_configuration.h"
#include "screen_language.h"
#include "screen_layout.h"
#include <chrono>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <vector>

class drawing_image;
class screen_toolbar_window;
class screen_window;

class screen_application
{
    private:
        friend class screen_application_probe;
        static constexpr std::chrono::milliseconds DISPLAY_POLL_INTERVAL{1000};
        static constexpr std::chrono::milliseconds SAVE_DELAY{350};
        static constexpr uint64_t PUMP_TIMEOUT_MILLISECOND = 16u;
        static constexpr double FALLBACK_VIEW_HEIGHT = 1.5;
        std::filesystem::path configuration_path;
        screen_configuration configuration;
        screen_language language;
        std::shared_ptr<const drawing_image> icon;
        std::shared_ptr<screen_toolbar_window> toolbar;
        std::shared_ptr<screen_window> target;
        std::weak_ptr<screen_window> last_window;
        easyvrui::pose_t layout_origin{{0.0, FALLBACK_VIEW_HEIGHT, 0.0}, {}};
        std::map<std::u32string, std::shared_ptr<screen_window>> window_map;
        std::vector<display_monitor_t> monitor_list;
        std::future<std::vector<display_monitor_t>> display_query;
        std::chrono::steady_clock::time_point poll_after{};
        std::optional<std::chrono::steady_clock::time_point> save_after;
        std::u32string pending_configuration_error;
        bool display_error_reported = false;
        bool save_error_reported = false;
        bool layout_anchored = false;
        bool exit_requested = false;

        static std::filesystem::path resolve_configuration_path(const std::filesystem::path &path);
        static double get_curvature_limit(double width);
        static void apply_window_pose(screen_window &item, const screen_window_pose_t &pose);
        static void apply_input_setting(screen_window &item, const screen_input_setting_t &setting);
        static bool match_display(const display_monitor_t &left, const display_monitor_t &right);
        void show_error(const std::u32string &message, screen_window *owner = nullptr);
        void configure_toolbar();
        void sync_display(std::vector<display_monitor_t> candidate_list);
        void bind_window(const std::shared_ptr<screen_window> &item);
        bool update_layout_origin();
        void anchor_layout();
        screen_window_pose_t get_anchored_pose(const screen_window_pose_t &pose) const;
        std::shared_ptr<screen_window> get_fallback_window() const;
        void select_window(const std::shared_ptr<screen_window> &item);
        void position_toolbar(bool refresh_density = false);
        void poll_display(std::chrono::steady_clock::time_point now);
        void schedule_save();
        void save_configuration();
        void reset_window(screen_window &item, const std::u32string &key);

    public:
        explicit screen_application(const std::filesystem::path &config_path = {});
        void run();
};