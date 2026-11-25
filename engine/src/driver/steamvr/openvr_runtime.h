#pragma once

#include "geometry/pose.h"
#include "geometry/vec3.h"
#include <openvr.h>
#include <cstdint>
#include <memory>
#include <optional>

using std::optional;
using std::unique_ptr;
class process_watch;

class openvr_runtime
{
    private:
        class implementation;
        unique_ptr<implementation> state;
        vr::IVRSystem *system_api = nullptr;
        vr::IVROverlay *overlay_api = nullptr;
        vr::IVRInput *input_api = nullptr;

    public:
        openvr_runtime();
        openvr_runtime(const openvr_runtime &) = delete;
        ~openvr_runtime();
        openvr_runtime &operator=(const openvr_runtime &) = delete;
        vr::IVRSystem *get_system() const;
        vr::IVROverlay *get_overlay() const;
        vr::IVRInput *get_input() const;
        bool wait_frame_sync(uint32_t timeout_millisecond);
        static unique_ptr<process_watch> find_running_server();
        static optional<pose_t> create_from_tracking(const vr::TrackedDevicePose_t &tracking);
        static optional<pose_t> create_from_matrix(const vr::HmdMatrix34_t &transform);
        static vr::HmdMatrix34_t get_matrix(const vec3_t &position, const vec3_t &x, const vec3_t &y, const vec3_t &z);
        static vr::HmdMatrix34_t get_matrix(const pose_t &transform);
};