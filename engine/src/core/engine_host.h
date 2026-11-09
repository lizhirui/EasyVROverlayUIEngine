#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <unordered_map>
#include <vector>
#include <exception>
#include <memory>
#include <mutex>

using std::exception_ptr;
using std::mutex;
using std::unique_ptr;
class graphics_renderer;
class desktop_application;
class bootstrap_server;
class ipc_server;
class keyboard_broker;
class openvr_runtime;
class overlay_manager;
class steamvr_input;
class service_runtime;
class process_watch;
struct process_identity_t;
struct input_provider_configuration_t;
struct service_frame_t;

class engine_host
{
    private:
        static constexpr char LANGUAGE_RELATIVE_PATH[] = "languages";
        static constexpr char STEAMVR_ACTION_MANIFEST_RELATIVE_PATH[] = "actions/actions.json";
        static constexpr char CONFIGURATION_FILE_NAME[] = "config.json";
        static constexpr uint32_t FRAME_SYNC_TIMEOUT_MILLISECOND = 100u;
        static constexpr std::chrono::milliseconds PROVIDER_UPDATE_INTERVAL{250};
        mutex runtime_mutex;
        mutex error_mutex;
        exception_ptr server_failure;
        bool shutdown_complete = false;
        unique_ptr<bootstrap_server> bootstrap;
        unique_ptr<keyboard_broker> physical_keyboard;
        unique_ptr<desktop_application> desktop;
        unique_ptr<openvr_runtime> vr;
        unique_ptr<steamvr_input> input;
        unique_ptr<graphics_renderer> graphics;
        std::unordered_map<uint32_t, unique_ptr<process_watch>> provider_process_map;
        std::chrono::steady_clock::time_point next_provider_update;
        unique_ptr<service_runtime> runtime;
        unique_ptr<overlay_manager> overlay_manager_instance;
        unique_ptr<ipc_server> server;

        process_identity_t launch_input_provider(const input_provider_configuration_t &definition);
        void stop_input_provider(const process_identity_t &process) noexcept;
        bool is_input_provider_alive(const process_identity_t &process) const;
        bool is_input_provider_matching(const process_identity_t &process, const std::filesystem::path &executable) const;
        void initialize_runtime();
        void report_server_diagnostic(exception_ptr error);
        void record_server_failure(exception_ptr error);
        void throw_server_failure();
        void initialize_input_provider(const std::vector<input_provider_configuration_t> &configuration_list);
        void handle_input_provider();
        bool handle_tracking();
        void handle_keyboard();
        void handle_desktop();
        void handle_rendering(const service_frame_t &frame);
        bool handle_frame();
        void shutdown();
        bool initialize();

    public:
        engine_host();
        engine_host(const engine_host &) = delete;
        ~engine_host();
        engine_host &operator=(const engine_host &) = delete;
        int32_t run();
};