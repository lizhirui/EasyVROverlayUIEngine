#include "openvr_runtime.h"
#include "common/error.h"
#include "driver/process/process_watch.h"
#include "geometry/pose.h"
#include "geometry/quat.h"
#include "geometry/vec3.h"
#include <openvr.h>
#include <Windows.h>
#include <TlHelp32.h>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace std;

class openvr_runtime::implementation
{
    private:
        bool initialized = false;

    public:
        implementation() = default;

        ~implementation()
        {
            if(initialized)
            {
                vr::VR_Shutdown();
            }
        }

        void mark_initialized()
        {
            initialized = true;
        }
};

openvr_runtime::openvr_runtime() : state(make_unique<implementation>())
{
    vr::EVRInitError error = vr::VRInitError_None;
    // SteamVR can exit between the readiness check and VR_Init. Background clients never request startup.
    system_api = vr::VR_Init(&error, vr::VRApplication_Background);
    REQUIRE(error == vr::VRInitError_None, error_key_t::openvr_initialization_failed, to_string(static_cast<int32_t>(error)));
    state->mark_initialized();
    REQUIRE(system_api != nullptr, error_key_t::steamvr_system_unavailable);
    overlay_api = vr::VROverlay();
    REQUIRE(overlay_api != nullptr, error_key_t::steamvr_overlay_unavailable);
    input_api = vr::VRInput();
    REQUIRE(input_api != nullptr, error_key_t::steamvr_input_unavailable);
}

openvr_runtime::~openvr_runtime() = default;

steamvr_process_t openvr_runtime::find_running_process_pair()
{
    static constexpr wchar_t SERVER_NAME[] = L"vrserver.exe";
    static constexpr wchar_t MONITOR_NAME[] = L"vrmonitor.exe";
    DWORD local_session = 0u;

    if(!vr::VR_IsRuntimeInstalled() || !ProcessIdToSessionId(GetCurrentProcessId(), &local_session))
    {
        return {};
    }

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0u);

    if(snapshot == INVALID_HANDLE_VALUE)
    {
        return {};
    }

    unique_ptr<void, decltype(&CloseHandle)> snapshot_owner(snapshot, &CloseHandle);
    PROCESSENTRY32W entry{};
    entry.dwSize = static_cast<DWORD>(sizeof(entry));
    steamvr_process_t result;
    filesystem::path server_directory;
    filesystem::path monitor_directory;

    for(BOOL found = Process32FirstW(snapshot, &entry);found;found = Process32NextW(snapshot, &entry))
    {
        bool is_server = CompareStringOrdinal(entry.szExeFile, -1, SERVER_NAME, -1, TRUE) == CSTR_EQUAL;
        DWORD session = 0u;

        if((!is_server && (CompareStringOrdinal(entry.szExeFile, -1, MONITOR_NAME, -1, TRUE) != CSTR_EQUAL)) || (!ProcessIdToSessionId(entry.th32ProcessID, &session) || (session != local_session)))
        {
            continue;
        }

        try
        {
            auto candidate = make_unique<process_watch>(static_cast<uint32_t>(entry.th32ProcessID));
            auto image = candidate->get_executable_path();
            auto &process = is_server ? result.server : result.monitor;
            const wchar_t *name = is_server ? SERVER_NAME : MONITOR_NAME;

            if((candidate->is_alive() && (CompareStringOrdinal(image.filename().c_str(), -1, name, -1, TRUE) == CSTR_EQUAL)) && (!process || (candidate->get_creation_time() > process->get_creation_time())))
            {
                (is_server ? server_directory : monitor_directory) = image.parent_path();
                process = move(candidate);
            }
        }
        catch(const engine_error &)
        {
        }
    }

    if((result.server && result.monitor) && (CompareStringOrdinal(server_directory.c_str(), -1, monitor_directory.c_str(), -1, TRUE) != CSTR_EQUAL))
    {
        return {};
    }

    return result;
}

bool openvr_runtime::is_ipc_ready(uint32_t server_id)
{
    static constexpr wchar_t NAMESPACE_PIPE[] = LR"(\\.\pipe\SteamVR_Namespace)";
    static constexpr wchar_t SERVER_PIPE_PREFIX[] = LR"(\\.\pipe\VR_ServerPipe_)";
    static constexpr wchar_t COMPOSITOR_PIPE_PREFIX[] = LR"(\\.\pipe\VR_CompositorPipe_)";
    wstring suffix = to_wstring(server_id);
    // The server and compositor pipe suffix is the vrserver PID published by SteamVR_Namespace.
    return (WaitNamedPipeW(NAMESPACE_PIPE, NMPWAIT_NOWAIT) && WaitNamedPipeW((SERVER_PIPE_PREFIX + suffix).c_str(), NMPWAIT_NOWAIT)) && WaitNamedPipeW((COMPOSITOR_PIPE_PREFIX + suffix).c_str(), NMPWAIT_NOWAIT);
}

vr::IVRSystem *openvr_runtime::get_system() const
{
    return system_api;
}

vr::IVROverlay *openvr_runtime::get_overlay() const
{
    return overlay_api;
}

vr::IVRInput *openvr_runtime::get_input() const
{
    return input_api;
}

bool openvr_runtime::wait_frame_sync(uint32_t timeout_millisecond)
{
    static constexpr char OPERATION[] = "IVROverlay::WaitFrameSync";
    vr::EVROverlayError error = overlay_api->WaitFrameSync(timeout_millisecond);

    if(error == vr::VROverlayError_None)
    {
        return true;
    }

    if(error == vr::VROverlayError_TimedOut)
    {
        return false;
    }

    fail(error_key_t::openvr_overlay_call_failed, vector<string>{OPERATION, to_string(static_cast<int32_t>(error))});
}

optional<pose_t> openvr_runtime::create_from_tracking(const vr::TrackedDevicePose_t &tracking)
{
    if(!tracking.bDeviceIsConnected || !tracking.bPoseIsValid)
    {
        return {};
    }

    return create_from_matrix(tracking.mDeviceToAbsoluteTracking);
}

optional<pose_t> openvr_runtime::create_from_matrix(const vr::HmdMatrix34_t &transform)
{
    const auto &m = transform.m;

    for(const auto &row : m)
    {
        for(float value : row)
        {
            if(!isfinite(value))
            {
                return {};
            }
        }
    }

    return pose_t{vec3_t{m[0][3], m[1][3], m[2][3]}, quat_t::create_from_axis_basis(vec3_t{m[0][0], m[1][0], m[2][0]}, vec3_t{m[0][1], m[1][1], m[2][1]}, vec3_t{m[0][2], m[1][2], m[2][2]})};
}

vr::HmdMatrix34_t openvr_runtime::get_matrix(const vec3_t &position, const vec3_t &x, const vec3_t &y, const vec3_t &z)
{
    static constexpr double COMPONENT_LIMIT = static_cast<double>(numeric_limits<float>::max());

    for(const auto &axis : {position, x, y, z})
    {
        REQUIRE(((isfinite(axis.x) && isfinite(axis.y)) && isfinite(axis.z)) && (((abs(axis.x) <= COMPONENT_LIMIT) && (abs(axis.y) <= COMPONENT_LIMIT)) && (abs(axis.z) <= COMPONENT_LIMIT)), error_key_t::finite_number_required, "OpenVR transform");
    }

    vr::HmdMatrix34_t result{{{static_cast<float>(x.x), static_cast<float>(y.x), static_cast<float>(z.x), static_cast<float>(position.x)}, {static_cast<float>(x.y), static_cast<float>(y.y), static_cast<float>(z.y), static_cast<float>(position.y)}, {static_cast<float>(x.z), static_cast<float>(y.z), static_cast<float>(z.z), static_cast<float>(position.z)}}};
    return result;
}

vr::HmdMatrix34_t openvr_runtime::get_matrix(const pose_t &transform)
{
    auto x = transform.rotation.rotate(vec3_t{1.0, 0.0, 0.0});
    auto y = transform.rotation.rotate(vec3_t{0.0, 1.0, 0.0});
    auto z = transform.rotation.rotate(vec3_t{0.0, 0.0, 1.0});
    return get_matrix(transform.position, x, y, z);
}