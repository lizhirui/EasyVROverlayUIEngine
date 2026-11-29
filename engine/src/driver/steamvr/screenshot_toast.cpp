#include "screenshot_toast.h"
#include "check_vr.h"
#include "openvr_runtime.h"
#include "overlay_sort_order.h"
#include "driver/process/application_environment.h"
#include "render/command/draw_text_command.h"
#include "render/command/fill_rounded_rectangle_command.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

using namespace std;

screenshot_toast::screenshot_toast(vr::IVRSystem &system, vr::IVROverlay &overlay, graphics_renderer &graphics, const u32string &code) : system(system), overlay(overlay), graphics(graphics), language({}, code), layout(get_stereo_layout({system.GetEyeToHeadTransform(vr::Eye_Left), system.GetEyeToHeadTransform(vr::Eye_Right)}))
{
}

screenshot_toast::~screenshot_toast()
{
    if(handle != vr::k_ulOverlayHandleInvalid)
    {
        overlay.DestroyOverlay(handle);
    }

    graphics.discard(SURFACE_ID);
}

void screenshot_toast::create_overlay()
{
    auto key = string(OVERLAY_PREFIX) + to_string(get_current_process_id());
    vr::VROverlayHandle_t created = vr::k_ulOverlayHandleInvalid;
    CHECK_VR(overlay.CreateOverlay(key.c_str(), OVERLAY_NAME, &created), "IVROverlay::CreateOverlay(screenshot)");

    try
    {
        CHECK_VR(overlay.SetOverlayInputMethod(created, vr::VROverlayInputMethod_None), "IVROverlay::SetOverlayInputMethod(screenshot)");
        CHECK_VR(overlay.SetOverlayFlag(created, vr::VROverlayFlags_IsPremultiplied, true), "IVROverlay::SetOverlayFlag(screenshot)");
        CHECK_VR(overlay.SetOverlayFlag(created, vr::VROverlayFlags_VisibleInDashboard, true), "IVROverlay::SetOverlayFlag(visible in dashboard)");
        CHECK_VR(overlay.SetOverlayFlag(created, vr::VROverlayFlags_SideBySide_Parallel, true), "IVROverlay::SetOverlayFlag(stereo screenshot)");
        CHECK_VR(overlay.SetOverlaySortOrder(created, static_cast<uint32_t>(overlay_sort_order_t::screenshot_toast)), "IVROverlay::SetOverlaySortOrder(screenshot)");
        CHECK_VR(overlay.SetOverlayWidthInMeters(created, static_cast<float>(static_cast<double>(layout.eye_width) * layout.meter_per_pixel)), "IVROverlay::SetOverlayWidthInMeters(screenshot)");
        auto transform = openvr_runtime::get_matrix(pose_t{{0.0, 0.0, -COMPOSITION_DISTANCE}, {}});
        CHECK_VR(overlay.SetOverlayTransformTrackedDeviceRelative(created, vr::k_unTrackedDeviceIndex_Hmd, &transform), "IVROverlay::SetOverlayTransformTrackedDeviceRelative(screenshot)");
    }
    catch(...)
    {
        overlay.DestroyOverlay(created);
        throw;
    }

    handle = created;
}

screenshot_toast::stereo_layout_t screenshot_toast::get_stereo_layout(const array<vr::HmdMatrix34_t, 2u> &eye_list)
{
    static constexpr double MAXIMUM_EYE_OFFSET = 0.10;
    stereo_layout_t result{};
    result.meter_per_pixel = ((APPARENT_WIDTH / static_cast<double>(WIDTH)) * COMPOSITION_DISTANCE) / APPARENT_DISTANCE;
    double half_width = 0.0;
    double half_height = 0.0;

    for(size_t index = 0u;index < eye_list.size();index++)
    {
        const auto &eye = eye_list[index];

        auto get_offset = [&](size_t axis)
        {
            double offset = static_cast<double>(eye.m[axis][3]);
            return (isfinite(offset) && (abs(offset) <= MAXIMUM_EYE_OFFSET)) ? offset : 0.0;
        };

        // Each eye sees the intersection of its sightlines to the distant panel with the foreground plane.
        double eye_depth = get_offset(2u);
        double fraction = (COMPOSITION_DISTANCE + eye_depth) / (APPARENT_DISTANCE + eye_depth);
        double width = (APPARENT_WIDTH * fraction) / result.meter_per_pixel;
        double height = (width * static_cast<double>(HEIGHT)) / static_cast<double>(WIDTH);
        double x = ((1.0 - fraction) * get_offset(0u)) / result.meter_per_pixel;
        double y = ((fraction - 1.0) * get_offset(1u)) / result.meter_per_pixel;
        result.panel_list[index] = {x - (width * 0.5), y - (height * 0.5), width, height};
        half_width = max(half_width, abs(x) + (width * 0.5));
        half_height = max(half_height, abs(y) + (height * 0.5));
    }

    // Keep one transparent pixel around each eye's image for filtering at the split.
    result.eye_width = static_cast<uint64_t>(ceil(half_width) + 1.0) * 2u;
    result.height = static_cast<uint64_t>(ceil(half_height) + 1.0) * 2u;

    for(size_t index = 0u;index < result.panel_list.size();index++)
    {
        auto &panel = result.panel_list[index];
        panel.left += (static_cast<double>(index) + 0.5) * static_cast<double>(result.eye_width);
        panel.top += static_cast<double>(result.height) * 0.5;
    }

    return result;
}

window_surface_t screenshot_toast::get_message_surface(const stereo_layout_t &layout, const language_pack &language, const u32string &key, uint64_t revision)
{
    window_surface_t result;
    result.id = SURFACE_ID;
    result.revision = revision;
    result.width = layout.eye_width * static_cast<uint64_t>(layout.panel_list.size());
    result.height = layout.height;
    result.order.push_back(NODE_ID);
    const auto &text = language.get_text(key);
    auto command_list = make_shared<drawing_command_list>();

    for(const auto &panel : layout.panel_list)
    {
        double scale = panel.width / static_cast<double>(WIDTH);
        double radius = CORNER_RADIUS * scale;
        double inset = TEXT_INSET * scale;
        uint64_t font_size = static_cast<uint64_t>(round(static_cast<double>(FONT_SIZE) * scale));
        command_list->push_back(make_unique<fill_rounded_rectangle_command>(panel, radius, radius, BACKGROUND_COLOR));
        command_list->push_back(make_unique<draw_text_command>(drawing_rectangle_t{panel.left + inset, panel.top, panel.width - (2.0 * inset), panel.height}, text, font_t{U"Segoe UI", font_size}, TEXT_COLOR, true));
    }

    result.node_map.emplace(NODE_ID, move(command_list));
    return result;
}

window_surface_t screenshot_toast::get_message_surface(const stereo_layout_t &layout, const language_pack &language, screenshot_target_t target, uint64_t revision)
{
    return get_message_surface(layout, language, (target == screenshot_target_t::window) ? U"screenshot_window_copied" : U"screenshot_global_copied", revision);
}

void screenshot_toast::check_overlay(vr::EVROverlayError result, const char *operation)
{
    if((result == vr::VROverlayError_InvalidHandle) || (result == vr::VROverlayError_UnknownOverlay))
    {
        abandon_handle();
    }

    CHECK_VR(result, operation);
}

void screenshot_toast::set_message(const u32string &key)
{
    surface = get_message_surface(layout, language, key, surface.revision + 1u);
    displayed_key = key;
}

void screenshot_toast::show_message(const u32string &key, chrono::steady_clock::time_point now)
{
    auto next = get_stereo_layout({system.GetEyeToHeadTransform(vr::Eye_Left), system.GetEyeToHeadTransform(vr::Eye_Right)});

    bool layout_changed = !ranges::equal(layout.panel_list, next.panel_list, [](const drawing_rectangle_t &left, const drawing_rectangle_t &right)
    {
        return ((left.left == right.left) && (left.top == right.top)) && ((left.width == right.width) && (left.height == right.height));
    });

    if(layout_changed)
    {
        if(handle != vr::k_ulOverlayHandleInvalid)
        {
            check_overlay(overlay.SetOverlayWidthInMeters(handle, static_cast<float>(static_cast<double>(next.eye_width) * next.meter_per_pixel)), "IVROverlay::SetOverlayWidthInMeters(screenshot)");
        }

        layout = next;
    }

    if(layout_changed || (displayed_key != key))
    {
        set_message(key);
    }

    const auto &rendered = graphics.get_surface(surface);

    if(handle == vr::k_ulOverlayHandleInvalid)
    {
        create_overlay();
    }

    if(submitted_generation != rendered.generation)
    {
        vr::Texture_t texture{rendered.texture.get(), vr::TextureType_DirectX, vr::ColorSpace_Gamma};
        graphics.flush_command_list();
        check_overlay(overlay.SetOverlayTexture(handle, &texture), "IVROverlay::SetOverlayTexture(screenshot)");
        graphics.flush_command_list();
        submitted_generation = rendered.generation;
        device_generation = graphics.get_device_generation();
    }

    if(!deadline || !get_visible())
    {
        check_overlay(overlay.ShowOverlay(handle), "IVROverlay::ShowOverlay(screenshot)");
    }

    deadline = now + VISIBLE_DURATION;
}

void screenshot_toast::show_toast(screenshot_target_t target, chrono::steady_clock::time_point now)
{
    show_message((target == screenshot_target_t::window) ? U"screenshot_window_copied" : U"screenshot_global_copied", now);
}

bool screenshot_toast::hide_toast()
{
    if(!deadline)
    {
        return false;
    }

    check_overlay(overlay.HideOverlay(handle), "IVROverlay::HideOverlay(screenshot)");
    deadline.reset();
    return true;
}

bool screenshot_toast::get_visible() const
{
    return (handle != vr::k_ulOverlayHandleInvalid) && overlay.IsOverlayVisible(handle);
}

bool screenshot_toast::update(chrono::steady_clock::time_point now)
{
    return (deadline && ((now >= *deadline) || (device_generation != graphics.get_device_generation()))) && hide_toast();
}

void screenshot_toast::abandon_handle()
{
    handle = vr::k_ulOverlayHandleInvalid;
    deadline.reset();
    submitted_generation = 0u;
}