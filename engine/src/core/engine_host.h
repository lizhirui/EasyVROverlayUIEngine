#pragma once

#include "common/screenshot_target.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <unordered_map>
#include <vector>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>

using std::exception_ptr;
using std::mutex;
using std::unique_ptr;
class graphics_renderer;
class screen_helper_client;
struct screen_info_t;
class vr_screenshot;
class screenshot_toast;
class clipboard_image_writer;
class desktop_application;
class desktop_pointer_input;
class desktop_keyboard_input;
class application_registry;
class bootstrap_server;
class ipc_server;
class keyboard_broker;
class openvr_runtime;
class overlay_manager;
class steamvr_input;
class service_runtime;
class ime_configuration;
class process_watch;
struct process_identity_t;
struct steamvr_process_t;
struct input_provider_configuration_t;
struct service_frame_t;

namespace asio
{
    class thread_pool;
}

class engine_host
{
    private:
        friend class steamvr_reconnect_probe;
        static constexpr char STEAMVR_ACTION_MANIFEST_RELATIVE_PATH[] = "actions/actions.json";
        static constexpr char CONFIGURATION_FILE_NAME[] = "config.json";
        static constexpr wchar_t USER_PROFILE_ENVIRONMENT_NAME[] = L"USERPROFILE";
        static constexpr wchar_t IME_CONFIGURATION_RELATIVE_PATH[] = L"easyvrui/ime.json";
        static constexpr uint32_t FRAME_SYNC_TIMEOUT_MILLISECOND = 100u;
        static constexpr std::chrono::milliseconds INPUT_PRESENT_BUDGET{3};
        static constexpr std::chrono::milliseconds STEAMVR_RETRY_INTERVAL{500};
        static constexpr std::chrono::milliseconds IDLE_UPDATE_INTERVAL{50};
        static constexpr std::chrono::milliseconds PROVIDER_UPDATE_INTERVAL{250};
        static constexpr std::chrono::milliseconds PROVIDER_SHUTDOWN_TIMEOUT{2000};
        static constexpr uint32_t SCREENSHOT_HIDE_FRAME_COUNT = 2u;
        static constexpr std::chrono::milliseconds SCREENSHOT_TOAST_RETRY_INTERVAL{100};
        static constexpr std::chrono::seconds SCREENSHOT_TOAST_RETRY_DURATION{1};
        static constexpr size_t CLIPBOARD_REQUEST_LIMIT = 32u;
        mutex runtime_mutex;
        std::condition_variable present_ready;
        uint64_t input_revision = 0u;
        uint64_t present_revision = 0u;
        uint64_t snapshot_revision = 0u;
        mutex error_mutex;
        exception_ptr server_failure;
        bool shutdown_complete = false;
        bool provider_shutdown_active = false;
        unique_ptr<bootstrap_server> bootstrap;
        unique_ptr<keyboard_broker> physical_keyboard;
        unique_ptr<desktop_application> desktop;
        unique_ptr<desktop_pointer_input> desktop_pointer;
        unique_ptr<desktop_keyboard_input> desktop_keyboard;
        unique_ptr<application_registry> application;
        unique_ptr<ime_configuration> ime_configuration_instance;
        unique_ptr<process_watch> steamvr_server;
        unique_ptr<process_watch> quitting_steamvr_server;
        unique_ptr<openvr_runtime> vr;
        unique_ptr<steamvr_input> input;
        unique_ptr<graphics_renderer> graphics;
        std::shared_ptr<screen_helper_client> screen_input_helper;
        std::vector<screen_info_t> screen_input_list;
        std::optional<int32_t> graphics_adapter;
        std::filesystem::path action_manifest;
        std::chrono::steady_clock::time_point next_steamvr_attempt;
        unique_ptr<vr_screenshot> screenshot;
        unique_ptr<screenshot_toast> screenshot_toast_instance;
        unique_ptr<clipboard_image_writer> screenshot_clipboard;
        std::atomic<size_t> clipboard_request_count{0u};
        unique_ptr<asio::thread_pool> clipboard_worker;
        screenshot_target_t screenshot_requested = screenshot_target_t::none;
        screenshot_target_t clipboard_screenshot_target = screenshot_target_t::none;
        screenshot_target_t copied_screenshot_target = screenshot_target_t::none;
        std::optional<bool> keyboard_mode_toast_requested;
        uint64_t screenshot_window_id = 0u;
        uint32_t screenshot_wait_frame_count = 0u;
        std::chrono::steady_clock::time_point screenshot_toast_next_attempt;
        std::chrono::steady_clock::time_point screenshot_toast_retry_deadline;
        std::unordered_map<uint32_t, unique_ptr<process_watch>> provider_process_map;
        std::vector<unique_ptr<process_watch>> provider_shutdown_list;
        std::chrono::steady_clock::time_point next_provider_update;
        std::chrono::steady_clock::time_point provider_shutdown_deadline;
        unique_ptr<service_runtime> runtime;
        unique_ptr<overlay_manager> overlay_manager_instance;
        unique_ptr<ipc_server> server;

        static std::chrono::steady_clock::time_point get_provider_update_deadline(std::chrono::steady_clock::time_point now);
        static std::chrono::steady_clock::time_point get_provider_shutdown_deadline(std::chrono::steady_clock::time_point now);
        std::function<std::optional<process_identity_t>()> launch_input_provider(const input_provider_configuration_t &definition);
        void stop_input_provider(const process_identity_t &process) noexcept;
        void wait_for_input_provider_shutdown() noexcept;
        bool is_input_provider_alive(const process_identity_t &process) const;
        bool is_input_provider_matching(const process_identity_t &process, const std::filesystem::path &executable) const;
        void initialize_runtime();
        void report_server_diagnostic(exception_ptr error);
        void record_server_failure(exception_ptr error);
        void throw_server_failure();
        void initialize_input_provider(const std::vector<input_provider_configuration_t> &configuration_list);
        void handle_input_provider();
        bool can_connect_steamvr(const steamvr_process_t &process, bool (*is_ipc_ready)(uint32_t)) const;
        void connect_steamvr();
        void disconnect_steamvr();
        void handle_steamvr_quit();
        bool handle_steamvr_frame();
        bool handle_tracking();
        void handle_keyboard();
        void handle_desktop();
        void discard_missing_window_list();
        void handle_rendering(const service_frame_t &frame);
        void publish_screen_state();
        void request_screenshot_capture(bool frame_ready);
        void handle_screenshot(bool frame_ready);
        bool handle_frame();
        void shutdown();
        bool initialize(bool persist_configuration);

    public:
        engine_host();
        engine_host(const engine_host &) = delete;
        ~engine_host();
        engine_host &operator=(const engine_host &) = delete;
        int32_t run(bool persist_configuration = true);
};