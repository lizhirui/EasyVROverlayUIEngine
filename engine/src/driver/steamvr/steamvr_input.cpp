#include "steamvr_input.h"
#include "check_vr.h"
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
    CHECK_VR(input.GetActionHandle(TRIGGER_ACTION_PATH, &trigger_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(GRIP_ACTION_PATH, &grip_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(JOYSTICK_ACTION_PATH, &joystick_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(JOYSTICK_PRESSED_ACTION_PATH, &joystick_pressed_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(PRIMARY_ACTION_PATH, &primary_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetActionHandle(SECONDARY_ACTION_PATH, &secondary_action), "IVRInput::GetActionHandle");
    CHECK_VR(input.GetInputSourceHandle(LEFT_INPUT_SOURCE_PATH, &source_map[U"left"]), "IVRInput::GetInputSourceHandle(left)");
    CHECK_VR(input.GetInputSourceHandle(RIGHT_INPUT_SOURCE_PATH, &source_map[U"right"]), "IVRInput::GetInputSourceHandle(right)");
}

void steamvr_input::update()
{
    vr::VRActiveActionSet_t active{};
    active.ulActionSet = action_set;
    active.ulRestrictedToDevice = vr::k_ulInvalidInputValueHandle;
    active.ulSecondaryActionSet = vr::k_ulInvalidActionSetHandle;
    CHECK_VR(input.UpdateActionState(&active, sizeof(active), 1u), "IVRInput::UpdateActionState");
}

vr::InputDigitalActionData_t steamvr_input::read_digital_action(vr::VRActionHandle_t action, const u32string &hand) const
{
    vr::InputDigitalActionData_t state{};
    CHECK_VR(input.GetDigitalActionData(action, &state, sizeof(state), source_map.at(hand)), "IVRInput::GetDigitalActionData");
    return state;
}

vr::InputAnalogActionData_t steamvr_input::read_analog_action(vr::VRActionHandle_t action, const u32string &hand) const
{
    vr::InputAnalogActionData_t state{};
    CHECK_VR(input.GetAnalogActionData(action, &state, sizeof(state), source_map.at(hand)), "IVRInput::GetAnalogActionData");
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
    auto joystick = read_analog_action(joystick_action, hand);

    if(joystick.bActive)
    {
        state.joystick_x = quantize_joystick_axis(joystick.x);
        state.joystick_y = quantize_joystick_axis(joystick.y);
    }

    return state;
}

bool steamvr_input::is_trigger_available(const u32string &hand) const
{
    return read_digital_action(trigger_action, hand).bActive;
}

bool steamvr_input::is_trigger_pressed(const u32string &hand) const
{
    return is_action_pressed(trigger_action, hand);
}

bool steamvr_input::is_grip_available(const u32string &hand) const
{
    return read_digital_action(grip_action, hand).bActive;
}

bool steamvr_input::is_grip_pressed(const u32string &hand) const
{
    return is_action_pressed(grip_action, hand);
}