#pragma once

#include "common/value.h"
#include <openvr.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

using std::u32string;
using std::unordered_map;
using std::filesystem::path;

class steamvr_input
{
    private:
        static constexpr float JOYSTICK_AXIS_MIN = -1.0f;
        static constexpr float JOYSTICK_AXIS_MAX = 1.0f;
        static constexpr float JOYSTICK_VALUE_MAX = 255.0f;
        static constexpr char ACTION_SET_PATH[] = "/actions/easyvr";
        static constexpr char TRIGGER_ACTION_PATH[] = "/actions/easyvr/in/trigger";
        static constexpr char GRIP_ACTION_PATH[] = "/actions/easyvr/in/grip";
        static constexpr char JOYSTICK_ACTION_PATH[] = "/actions/easyvr/in/joystick";
        static constexpr char JOYSTICK_PRESSED_ACTION_PATH[] = "/actions/easyvr/in/joystick_pressed";
        static constexpr char PRIMARY_ACTION_PATH[] = "/actions/easyvr/in/primary";
        static constexpr char SECONDARY_ACTION_PATH[] = "/actions/easyvr/in/secondary";
        static constexpr char LEFT_INPUT_SOURCE_PATH[] = "/user/hand/left";
        static constexpr char RIGHT_INPUT_SOURCE_PATH[] = "/user/hand/right";
        vr::IVRInput &input;
        vr::VRActionSetHandle_t action_set = vr::k_ulInvalidActionSetHandle;
        vr::VRActionHandle_t trigger_action = vr::k_ulInvalidActionHandle;
        vr::VRActionHandle_t grip_action = vr::k_ulInvalidActionHandle;
        vr::VRActionHandle_t joystick_action = vr::k_ulInvalidActionHandle;
        vr::VRActionHandle_t joystick_pressed_action = vr::k_ulInvalidActionHandle;
        vr::VRActionHandle_t primary_action = vr::k_ulInvalidActionHandle;
        vr::VRActionHandle_t secondary_action = vr::k_ulInvalidActionHandle;
        unordered_map<u32string, vr::VRInputValueHandle_t> source_map;

        vr::InputDigitalActionData_t read_digital_action(vr::VRActionHandle_t action, const u32string &hand) const;
        vr::InputAnalogActionData_t read_analog_action(vr::VRActionHandle_t action, const u32string &hand) const;
        bool is_action_pressed(vr::VRActionHandle_t action, const u32string &hand) const;
        static uint8_t quantize_joystick_axis(float value);

    public:
        steamvr_input(vr::IVRInput &input, const path &manifest);
        void update();
        controller_input_t get_controller_input(const u32string &hand) const;
        bool is_trigger_available(const u32string &hand) const;
        bool is_trigger_pressed(const u32string &hand) const;
        bool is_grip_available(const u32string &hand) const;
        bool is_grip_pressed(const u32string &hand) const;
};