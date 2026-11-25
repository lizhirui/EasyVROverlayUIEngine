#pragma once

#include "common/value.h"
#include "geometry/pose.h"
#include <openvr.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>

using std::u32string;
using std::unordered_map;
using std::filesystem::path;

struct pointer_pose_state_t
{
    std::optional<pose_t> tip;
    std::optional<std::chrono::steady_clock::time_point> fallback_since;
};

class steamvr_input
{
    private:
        static constexpr float JOYSTICK_AXIS_MIN = -1.0f;
        static constexpr float JOYSTICK_AXIS_MAX = 1.0f;
        static constexpr float JOYSTICK_VALUE_MAX = 255.0f;
        static constexpr char ACTION_SET_PATH[] = "/actions/easyvrui";
        static constexpr char POSE_ACTION_SET_PATH[] = "/actions/easyvrui_pose";
        static constexpr char TRIGGER_ACTION_PATH[] = "/actions/easyvrui/in/trigger";
        static constexpr char TRIGGER_VALUE_ACTION_PATH[] = "/actions/easyvrui/in/trigger_value";
        static constexpr char POINTER_POSE_ACTION_PATH[] = "/actions/easyvrui_pose/in/pointer_pose";
        static constexpr size_t ACTIVE_ACTION_SET_COUNT = 3u;
        static constexpr auto POINTER_POSE_FALLBACK_INTERVAL = std::chrono::milliseconds(80);
        static constexpr char GRIP_ACTION_PATH[] = "/actions/easyvrui/in/grip";
        static constexpr char JOYSTICK_ACTION_PATH[] = "/actions/easyvrui/in/joystick";
        static constexpr char JOYSTICK_PRESSED_ACTION_PATH[] = "/actions/easyvrui/in/joystick_pressed";
        static constexpr char PRIMARY_ACTION_PATH[] = "/actions/easyvrui/in/primary";
        static constexpr char SECONDARY_ACTION_PATH[] = "/actions/easyvrui/in/secondary";
        static constexpr char LEFT_INPUT_SOURCE_PATH[] = "/user/hand/left";
        static constexpr char RIGHT_INPUT_SOURCE_PATH[] = "/user/hand/right";
        vr::IVRInput &input;
        vr::VRActionSetHandle_t action_set = vr::k_ulInvalidActionSetHandle;
        vr::VRActionSetHandle_t pose_action_set = vr::k_ulInvalidActionSetHandle;
        vr::VRActionHandle_t trigger_action = vr::k_ulInvalidActionHandle;
        vr::VRActionHandle_t trigger_value_action = vr::k_ulInvalidActionHandle;
        vr::VRActionHandle_t pointer_pose_action = vr::k_ulInvalidActionHandle;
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
        void update(bool left_interacting, bool right_interacting);
        static std::array<vr::VRActiveActionSet_t, ACTIVE_ACTION_SET_COUNT> create_active_action_set_list(vr::VRActionSetHandle_t interaction, vr::VRActionSetHandle_t pose, vr::VRInputValueHandle_t left, vr::VRInputValueHandle_t right, bool left_interacting, bool right_interacting);
        controller_input_t get_controller_input(const u32string &hand) const;
        std::optional<pose_t> get_pointer_pose(const u32string &hand, float prediction) const;
        std::optional<pose_t> get_render_model_tip(const u32string &hand, vr::IVRSystem &system, vr::TrackedDeviceIndex_t index, const pose_t &device) const;
        static std::optional<pose_t> resolve_render_model_tip(const pose_t &device, const vr::RenderModel_ComponentState_t &component);
        static pose_t resolve_pointer_pose(pointer_pose_state_t &state, const std::optional<pose_t> &tip, const pose_t &fallback, std::chrono::steady_clock::time_point now);
};