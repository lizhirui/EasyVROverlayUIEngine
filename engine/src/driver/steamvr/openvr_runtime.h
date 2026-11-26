#pragma once

#include "driver/process/process_watch.h"
#include "geometry/pose.h"
#include "geometry/vec3.h"
#include <openvr.h>
#include <cstdint>
#include <memory>
#include <optional>

using std::optional;
using std::unique_ptr;

struct steamvr_process_t
{
    unique_ptr<process_watch> server;
    unique_ptr<process_watch> monitor;
};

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
        static steamvr_process_t find_running_process_pair();
        static bool is_ipc_ready(uint32_t server_id);
        static optional<pose_t> create_from_tracking(const vr::TrackedDevicePose_t &tracking);
        static optional<pose_t> create_from_matrix(const vr::HmdMatrix34_t &transform);
        static vr::HmdMatrix34_t get_matrix(const vec3_t &position, const vec3_t &x, const vec3_t &y, const vec3_t &z);
        static vr::HmdMatrix34_t get_matrix(const pose_t &transform);
};