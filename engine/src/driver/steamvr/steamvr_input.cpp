#include "steamvr_input.h"
#include "check_vr.h"
#include "openvr_runtime.h"
#include <openvr.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>

using namespace std;

steamvr_input::steamvr_input(vr::IVRInput &input, const filesystem::path &manifest) : input(input)
{
    auto manifest_path = filesystem::absolute(manifest).u8string();
    CHECK_VR(input.SetActionManifestPath(reinterpret_cast<const char *>(manifest_path.c_str())), "IVRInput::SetActionManifestPath");
    CHECK_VR(input.GetActionSetHandle(ACTION_SET_PATH, &action_set), "IVRInput::GetActionSetHandle");
    CHECK_VR(input.GetActionSetHandle(POSE_ACTION_SET_PATH, &pose_action_set), "IVRInput::GetActionSetHandle");
    CHECK_VR(input.GetActionHandle(TRIGGER_ACTION_PATH, &trigger_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(TRIGGER_VALUE_ACTION_PATH, &trigger_value_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(POINTER_POSE_ACTION_PATH, &pointer_pose_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(GRIP_ACTION_PATH, &grip_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(JOYSTICK_ACTION_PATH, &joystick_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(JOYSTICK_PRESSED_ACTION_PATH, &joystick_pressed_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(PRIMARY_ACTION_PATH, &primary_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(SECONDARY_ACTION_PATH, &secondary_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetInputSourceHandle(LEFT_INPUT_SOURCE_PATH, &source_map[U"left"]), "IVRInput::GetInputSourceHandle(left)");
    CHECK_VR(input.GetInputSourceHandle(RIGHT_INPUT_SOURCE_PATH, &source_map[U"right"]), "IVRInput::GetInputSourceHandle(right)");
    update(false, false);
}

array<vr::VRActiveActionSet_t, steamvr_input::ACTIVE_ACTION_SET_COUNT> steamvr_input::create_active_action_set_list(vr::VRActionSetHandle_t interaction, vr::VRActionSetHandle_t pose, vr::VRInputValueHandle_t left, vr::VRInputValueHandle_t right, bool left_interacting, bool right_interacting)
{
    return {vr::VRActiveActionSet_t{pose, vr::k_ulInvalidInputValueHandle, vr::k_ulInvalidActionSetHandle, 0u, 0}, vr::VRActiveActionSet_t{interaction, left, vr::k_ulInvalidActionSetHandle, 0u, left_interacting ? vr::k_nActionSetOverlayGlobalPriorityMax : 0}, vr::VRActiveActionSet_t{interaction, right, vr::k_ulInvalidActionSetHandle, 0u, right_interacting ? vr::k_nActionSetOverlayGlobalPriorityMax : 0}};
}

void steamvr_input::update(bool left_interacting, bool right_interacting)
{
    auto active = create_active_action_set_list(action_set, pose_action_set, source_map.at(U"left"), source_map.at(U"right"), left_interacting, right_interacting);
    CHECK_VR(input.UpdateActionState(active.data(), sizeof(vr::VRActiveActionSet_t), static_cast<uint32_t>(active.size())), "IVRInput::UpdateActionState");
}

vr::InputDigitalActionData_t steamvr_input::read_digital_action(vr::VRActionHandle_t action, const u32string &hand) const
{
    vr::InputDigitalActionData_t state{};
    auto result = input.GetDigitalActionData(action, &state, sizeof(state), source_map.at(hand));

    if((result == vr::VRInputError_NoData) || (result == vr::VRInputError_InvalidDevice))
    {
        return {};
    }

    CHECK_VR(result, "IVRInput::GetDigitalActionData");
    return state;
}

optional<pose_t> steamvr_input::get_pointer_pose(const u32string &hand, float prediction) const
{
    vr::InputPoseActionData_t state{};
    auto source = source_map.at(hand);
    auto error = input.GetPoseActionDataForNextFrame(pointer_pose_action, vr::TrackingUniverseStanding, &state, sizeof(state), source);

    if((error == vr::VRInputError_None) && state.bActive)
    {
        if(auto pose = openvr_runtime::create_from_tracking(state.pose))
        {
            return pose;
        }
    }

    state = {};
    error = input.GetPoseActionDataRelativeToNow(pointer_pose_action, vr::TrackingUniverseStanding, prediction, &state, sizeof(state), source);
    return ((error == vr::VRInputError_None) && state.bActive) ? openvr_runtime::create_from_tracking(state.pose) : nullopt;
}

optional<pose_t> steamvr_input::resolve_render_model_tip(const pose_t &device, const vr::RenderModel_ComponentState_t &component)
{
    auto local = openvr_runtime::create_from_matrix(component.mTrackingToComponentLocal);
    return local ? optional<pose_t>{device * (*local)} : nullopt;
}

optional<pose_t> steamvr_input::get_render_model_tip(const u32string &hand, vr::IVRSystem &system, vr::TrackedDeviceIndex_t index, const pose_t &device) const
{
    auto model = vr::VRRenderModels();

    if(model == nullptr)
    {
        return {};
    }

    array<char, vr::k_unMaxPropertyStringSize> name{};
    vr::ETrackedPropertyError error = vr::TrackedProp_Success;
    uint32_t length = system.GetStringTrackedDeviceProperty(index, vr::Prop_RenderModelName_String, name.data(), static_cast<uint32_t>(name.size()), &error);

    if(((error != vr::TrackedProp_Success) || (length <= 1u)) || (length > name.size()))
    {
        return {};
    }

    vr::RenderModel_ControllerMode_State_t mode{};
    vr::RenderModel_ComponentState_t component{};

    if(model->GetComponentStateForDevicePath(name.data(), vr::k_pch_Controller_Component_Tip, source_map.at(hand), &mode, &component))
    {
        return resolve_render_model_tip(device, component);
    }

    vr::VRControllerState_t controller{};

    if(model->RenderModelHasComponent(name.data(), vr::k_pch_Controller_Component_Tip) && system.GetControllerState(index, &controller, sizeof(controller)))
    {
        if(model->GetComponentState(name.data(), vr::k_pch_Controller_Component_Tip, &controller, &mode, &component))
        {
            return resolve_render_model_tip(device, component);
        }
    }

    return {};
}

pose_t steamvr_input::resolve_pointer_pose(pointer_pose_state_t &state, const optional<pose_t> &tip, const pose_t &fallback, chrono::steady_clock::time_point now)
{
    if(tip && tip->is_finite())
    {
        state = {*tip, {}};
        return *tip;
    }

    if(!state.tip)
    {
        return fallback;
    }

    if(!state.fallback_since)
    {
        state.fallback_since = now;
    }

    auto duration = now - (*state.fallback_since);

    if(duration >= POINTER_POSE_FALLBACK_INTERVAL)
    {
        state = {};
        return fallback;
    }

    double fraction = chrono::duration<double>(duration).count() / chrono::duration<double>(POINTER_POSE_FALLBACK_INTERVAL).count();
    return {(state.tip->position * (1.0 - fraction)) + (fallback.position * fraction), quat_t::blend(state.tip->rotation, fallback.rotation, fraction)};
}

vr::InputAnalogActionData_t steamvr_input::read_analog_action(vr::VRActionHandle_t action, const u32string &hand) const
{
    vr::InputAnalogActionData_t state{};
    auto result = input.GetAnalogActionData(action, &state, sizeof(state), source_map.at(hand));

    if((result == vr::VRInputError_NoData) || (result == vr::VRInputError_InvalidDevice))
    {
        return {};
    }

    CHECK_VR(result, "IVRInput::GetAnalogActionData");
    return state;
}

bool steamvr_input::is_action_pressed(vr::VRActionHandle_t action, const u32string &hand) const
{
    auto state = read_digital_action(action, hand);
    return state.bActive && state.bState;
}

uint8_t steamvr_input::quantize_joystick_axis(float value)
{
    if(isnan(value))
    {
        return controller_input_t::JOYSTICK_NEUTRAL;
    }

    auto clamped_value = clamp(value, JOYSTICK_AXIS_MIN, JOYSTICK_AXIS_MAX);
    auto normalized_value = (clamped_value - JOYSTICK_AXIS_MIN) / (JOYSTICK_AXIS_MAX - JOYSTICK_AXIS_MIN);
    return static_cast<uint8_t>(lround(normalized_value * JOYSTICK_VALUE_MAX));
}

controller_input_t steamvr_input::get_controller_input(const u32string &hand) const
{
    controller_input_t state{};
    state.trigger = is_action_pressed(trigger_action, hand);
    state.grip = is_action_pressed(grip_action, hand);
    state.joystick_pressed = is_action_pressed(joystick_pressed_action, hand);
    state.primary = is_action_pressed(primary_action, hand);
    state.secondary = is_action_pressed(secondary_action, hand);
    vr::InputAnalogActionData_t trigger{};

    if((input.GetAnalogActionData(trigger_value_action, &trigger, sizeof(trigger), source_map.at(hand)) == vr::VRInputError_None) && (trigger.bActive && isfinite(trigger.x)))
    {
        state.trigger_value = clamp(static_cast<double>(trigger.x), 0.0, 1.0);
    }

    auto joystick = read_analog_action(joystick_action, hand);

    if(joystick.bActive)
    {
        state.joystick_x = quantize_joystick_axis(joystick.x);
        state.joystick_y = quantize_joystick_axis(joystick.y);
    }

    return state;
}