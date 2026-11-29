#pragma once

#include "common/screenshot_target.h"
#include "driver/graphics/graphics_renderer.h"
#include "localization/language_pack.h"
#include <array>
#include <openvr.h>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

class screenshot_toast
{
    private:
        friend class screenshot_toast_probe;

        struct stereo_layout_t
        {
            std::array<drawing_rectangle_t, 2u> panel_list;
            uint64_t eye_width;
            uint64_t height;
            double meter_per_pixel;
        };

        static constexpr uint64_t SURFACE_ID = 0u;
        static constexpr uint64_t NODE_ID = 1u;
        static constexpr uint64_t WIDTH = 840u;
        static constexpr uint64_t HEIGHT = 132u;
        static constexpr uint64_t FONT_SIZE = 34u;
        static constexpr double TEXT_INSET = 24.0;
        static constexpr double CORNER_RADIUS = 24.0;
        static constexpr uint32_t BACKGROUND_COLOR = 0x171d2ad9u;
        static constexpr uint32_t TEXT_COLOR = 0xffffffffu;
        static constexpr double APPARENT_WIDTH = 0.39;
        static constexpr double APPARENT_DISTANCE = 0.90;
        static constexpr double COMPOSITION_DISTANCE = 0.12;
        static constexpr std::chrono::seconds VISIBLE_DURATION{2};
        static constexpr char OVERLAY_PREFIX[] = "com.easyvrui.screenshot_toast.";
        static constexpr char OVERLAY_NAME[] = "EasyVRUI screenshot notification";
        vr::IVRSystem &system;
        vr::IVROverlay &overlay;
        graphics_renderer &graphics;
        language_pack language;
        stereo_layout_t layout;
        window_surface_t surface;
        vr::VROverlayHandle_t handle = vr::k_ulOverlayHandleInvalid;
        uint64_t submitted_generation = 0u;
        uint64_t device_generation = 0u;
        std::u32string displayed_key;
        std::optional<std::chrono::steady_clock::time_point> deadline;

        static stereo_layout_t get_stereo_layout(const std::array<vr::HmdMatrix34_t, 2u> &eye_list);
        static window_surface_t get_message_surface(const stereo_layout_t &layout, const language_pack &language, const std::u32string &key, uint64_t revision);
        static window_surface_t get_message_surface(const stereo_layout_t &layout, const language_pack &language, screenshot_target_t target, uint64_t revision);
        void create_overlay();
        void check_overlay(vr::EVROverlayError result, const char *operation);
        void set_message(const std::u32string &key);

    public:
        screenshot_toast(vr::IVRSystem &system, vr::IVROverlay &overlay, graphics_renderer &graphics, const std::u32string &language);
        ~screenshot_toast();
        screenshot_toast(const screenshot_toast &) = delete;
        screenshot_toast &operator=(const screenshot_toast &) = delete;
        void show_message(const std::u32string &key, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void show_toast(screenshot_target_t target, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        bool hide_toast();
        bool get_visible() const;
        bool update(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void abandon_handle();
};