#pragma once

#include "core/service_runtime.h"
#include "openvr_runtime.h"
#include "overlay_sort_order.h"
#include "steamvr_input.h"
#include "driver/graphics/graphics_renderer.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <memory>

using std::shared_ptr;
using std::string;
using std::u32string;
using std::unique_ptr;

class overlay_manager
{
    private:
        static constexpr size_t BEAM_TEXTURE_WIDTH = 1024u;
        static constexpr size_t BEAM_TEXTURE_HEIGHT = 64u;
        static constexpr size_t TEXTURE_PIXEL_BYTE_COUNT = 4u;
        static constexpr size_t GREEN_CHANNEL_OFFSET = 1u;
        static constexpr size_t RED_CHANNEL_OFFSET = 2u;
        static constexpr size_t ALPHA_CHANNEL_OFFSET = 3u;
        static constexpr size_t BEAM_CORE_HALF_HEIGHT = 2u;
        static constexpr uint8_t COLOR_CHANNEL_MAXIMUM = 255u;
        static constexpr uint8_t BEAM_EDGE_ALPHA = 150u;
        static constexpr uint8_t BEAM_CORE_GREEN = 250u;
        static constexpr uint8_t BEAM_EDGE_GREEN = 190u;
        static constexpr uint8_t BEAM_CORE_BLUE = 225u;
        static constexpr uint8_t BEAM_EDGE_BLUE = 65u;
        static constexpr float TRACKING_PREDICTION_SECOND = 0.015f;
        static constexpr double POINTER_PITCH_DEGREE = -35.0;
        static constexpr double POINTER_FORWARD_OFFSET = 0.050;
        static constexpr double POINTER_SIDE_OFFSET = 0.030;
        static constexpr double POINTER_VERTICAL_OFFSET = -0.065;
        static constexpr uint32_t WINDOW_SORT_ORDER = static_cast<uint32_t>(overlay_sort_order_t::window);
        static constexpr uint32_t LASER_SORT_ORDER = static_cast<uint32_t>(overlay_sort_order_t::laser);
        static constexpr double BEAM_TARGET_OFFSET = 0.002;
        static constexpr size_t DOT_TEXTURE_EDGE = 64u;
        static constexpr double DOT_SURFACE_OFFSET = 0.0015;
        static constexpr double DOT_WIDTH_PER_METER = 0.006;
        static constexpr double DOT_MINIMUM_WIDTH = 0.004;
        static constexpr double DOT_MAXIMUM_WIDTH = 0.011;
        static constexpr double MINIMUM_BEAM_LENGTH = 0.020;
        static constexpr double BEAM_THICKNESS_SCALE = 16.0;
        static constexpr double BEAM_BASE_THICKNESS = 0.010;
        static constexpr double MINIMUM_BEAM_ASPECT = 0.01;
        static constexpr double MAXIMUM_BEAM_ASPECT = 100.0;
        static constexpr double BEAM_NORMAL_AXIS_THRESHOLD = 0.9;
        static constexpr double MAXIMUM_BACK_SAG_ERROR_METERS = 0.001;
        static constexpr uint32_t RESERVED_OVERLAY_COUNT = 7u;
        inline static const u32string LEFT_HAND = U"left";
        inline static const u32string RIGHT_HAND = U"right";
        inline static const u32string HEAD_FRAME = U"head";
        static constexpr char OVERLAY_PREFIX[] = "com.easyvrui.service.";
        static constexpr char LASER_OVERLAY_SEGMENT[] = ".laser.";
        static constexpr char DOT_OVERLAY_SEGMENT[] = ".laser_dot.";
        static constexpr char DOT_OVERLAY_TITLE[] = "EasyVRUI laser contact";
        static constexpr char WINDOW_OVERLAY_SEGMENT[] = ".window.";
        static constexpr char BACK_OVERLAY_SUFFIX[] = ".back";
        static constexpr char LASER_OVERLAY_TITLE[] = "EasyVRUI laser";
        static constexpr char SUBMIT_TEXTURE_OPERATION[] = "IVROverlay::SetOverlayTexture";
        static constexpr char CREATE_LASER_OPERATION[] = "IVROverlay::CreateOverlay(laser)";
        static constexpr char SET_LASER_INPUT_OPERATION[] = "IVROverlay::SetOverlayInputMethod(laser)";
        static constexpr char SET_LASER_ORDER_OPERATION[] = "IVROverlay::SetOverlaySortOrder(laser)";
        static constexpr char CREATE_WINDOW_OPERATION[] = "IVROverlay::CreateOverlay(window)";
        static constexpr char SET_WINDOW_INPUT_OPERATION[] = "IVROverlay::SetOverlayInputMethod(window)";
        static constexpr char SET_WINDOW_ALPHA_OPERATION[] = "IVROverlay::SetOverlayFlag";
        static constexpr char SET_BACK_TEXTURE_BOUNDS_OPERATION[] = "IVROverlay::SetOverlayTextureBounds(back)";
        static constexpr char SET_BACK_TEXEL_ASPECT_OPERATION[] = "IVROverlay::SetOverlayTexelAspect(back)";
        static constexpr char SET_WINDOW_WIDTH_OPERATION[] = "IVROverlay::SetOverlayWidthInMeters(window)";
        static constexpr char SET_WINDOW_CURVATURE_OPERATION[] = "IVROverlay::SetOverlayCurvature(window)";
        static constexpr char MOVE_WINDOW_OPERATION[] = "IVROverlay::SetOverlayTransformAbsolute(window)";
        static constexpr char SET_WINDOW_ORDER_OPERATION[] = "IVROverlay::SetOverlaySortOrder(window)";
        static constexpr char SHOW_WINDOW_OPERATION[] = "IVROverlay::ShowOverlay(window)";
        static constexpr char SET_LASER_LENGTH_OPERATION[] = "IVROverlay::SetOverlayWidthInMeters(laser)";
        static constexpr char SET_LASER_THICKNESS_OPERATION[] = "IVROverlay::SetOverlayTexelAspect";
        static constexpr char MOVE_LASER_OPERATION[] = "IVROverlay::SetOverlayTransformAbsolute(laser)";
        static constexpr char SHOW_LASER_OPERATION[] = "IVROverlay::ShowOverlay(laser)";
        static constexpr char HIDE_LASER_OPERATION[] = "IVROverlay::HideOverlay(laser)";
        friend class overlay_recovery_probe;
        friend class graphics_audit_beam_probe;
        class implementation;
        unique_ptr<implementation> state;
        openvr_runtime &vr;
        steamvr_input &input;
        graphics_renderer &graphics;
        shared_ptr<void> beam_texture;
        shared_ptr<void> dot_texture;
        string prefix;
        bool handles_abandoned = false;

        void destroy(vr::VROverlayHandle_t handle) noexcept;
        void invalidate_texture_list();
        void create_beam_texture();
        void get_tracking(service_runtime &runtime);
        void render_window_list(service_runtime &runtime, const service_frame_t &frame);
        void render_beam(const u32string &hand, const service_frame_t &frame);
        void render_dot(const u32string &hand, const service_frame_t &frame);
        void render_beam_list(const service_frame_t &frame);
        void render_world_origin_marker(const service_frame_t &frame);

    public:
        overlay_manager(openvr_runtime &vr, steamvr_input &input, graphics_renderer &graphics);
        ~overlay_manager();
        void abandon_handles() noexcept;
        bool process_quit_event();
        void update_input_priority();
        bool update_tracking(service_runtime &runtime);
        void discard_missing_window_list(const service_frame_t &frame);
        void render(service_runtime &runtime, const service_frame_t &frame);
        void discard(uint64_t window);
        size_t get_count() const;
};