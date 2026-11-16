#pragma once

#include "configuration_window.h"
#include "screen_window.h"
#include "translator_window.h"
#include <easyvrui.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class demo_scene
{
    private:
        static constexpr double DEFAULT_LEFT = -0.45;
        static constexpr double DEFAULT_HORIZONTAL_STEP = 0.35;
        static constexpr double DEFAULT_TOP = 0.05;
        static constexpr double DEFAULT_DEPTH = -0.15;
        static constexpr uint64_t DEFAULT_COLUMN_COUNT = 3u;
        static constexpr uint64_t TWO_DIGIT_BOUNDARY = 10u;
        static constexpr double DUPLICATE_GAP = 0.08;
        static constexpr double DUPLICATE_DEPTH = 0.02;
        static constexpr easyvrui::vec3_t DIALOG_POSITION{0.0, 0.04, 0.06};
        static constexpr easyvrui::vec3_t SCREEN_WINDOW_POSITION{0.55, 0.0, 0.05};
        static constexpr easyvrui::vec3_t RIGHT_POSITION{0.0, 0.06, 0.2};
        static constexpr easyvrui::vec3_t RIGHT_ROTATION{-60.0, -90.0, 10.0};
        static constexpr double RIGHT_PHYSICAL_SCALE = 0.28;
        uint64_t counter = 0u;
        uint64_t screen_window_count = 0u;
        std::unordered_map<uint64_t, uint64_t> duplicate_count_map;
        std::unordered_map<uint64_t, std::weak_ptr<configuration_window>> dialog_map;
        std::unordered_map<uint64_t, std::vector<std::weak_ptr<screen_window>>> screen_window_map;
        std::vector<std::weak_ptr<easyvrui::window>> window_list;

        std::u32string get_window_title() const;
        void remove_screen_window(uint64_t owner_id, uint64_t viewer_id);
        void window_instance_closed(easyvrui::event_data_t &event);
        void window_dialog_finished(const std::weak_ptr<translator_window> &owner, uint64_t owner_id, easyvrui::event_data_t &event);
        void track_window(const std::shared_ptr<easyvrui::window> &item);
        void button_dialog_click(const std::weak_ptr<translator_window> &owner);
        void button_duplicate_click(const std::weak_ptr<translator_window> &owner);
        void button_screen_viewer_click(const std::weak_ptr<translator_window> &owner);

    public:
        demo_scene() = default;
        ~demo_scene();
        demo_scene(const demo_scene &) = delete;
        demo_scene &operator=(const demo_scene &) = delete;
        std::shared_ptr<translator_window> create_window(const easyvrui::reference_object_t &reference = {}, std::optional<easyvrui::vec3_t> position = std::nullopt, std::optional<easyvrui::vec3_t> rotation = std::nullopt, std::optional<easyvrui::startup_position_t> startup = std::nullopt, std::optional<double> physical_scale = std::nullopt, bool lock_world = false);
        std::shared_ptr<translator_window> duplicate_window(translator_window &source);
        std::shared_ptr<configuration_window> show_configuration_dialog(const std::shared_ptr<translator_window> &owner);
        std::shared_ptr<screen_window> show_screen_window(const std::shared_ptr<translator_window> &owner);
        void set_up_scene();
};