#pragma once

#include "driver/process/process_watch.h"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class service_runtime;
struct window_surface_t;

class desktop_application
{
    private:
        static constexpr std::chrono::seconds START_TIMEOUT{10};
        static constexpr char32_t HEAD_REFERENCE[] = U"head";
        std::filesystem::path executable;
        std::vector<std::u32string> argument_list;
        bool run_as_administrator = false;
        std::unique_ptr<process_watch> process;
        std::future<std::unique_ptr<process_watch>> process_launch;
        std::unordered_map<uint64_t, process_identity_t> launch_session_map;
        std::unordered_set<uint64_t> session_set;
        uint64_t session = 0u;
        uint64_t command_window = 0u;
        bool pending = false;
        bool queued_toggle = false;
        std::optional<bool> target_visible;
        std::chrono::steady_clock::time_point deadline;

        static std::chrono::steady_clock::time_point get_start_deadline(std::chrono::steady_clock::time_point now);
        void clear_request();
        void finish_launch();
        std::shared_ptr<window_surface_t> find_surface(const service_runtime &runtime) const;
        bool has_tracking(const service_runtime &runtime, const window_surface_t &surface) const;
        void send_visibility(service_runtime &runtime, const window_surface_t &surface);

    public:
        desktop_application(std::filesystem::path executable, std::vector<std::u32string> argument_list, bool run_as_administrator = false);
        ~desktop_application();
        desktop_application(const desktop_application &) = delete;
        desktop_application &operator=(const desktop_application &) = delete;
        void start_hidden();
        void request_toggle();
        void observe_session(uint64_t id, const process_identity_t &identity);
        void disconnect_session(uint64_t id);
        uint64_t get_session_id() const;
        void update(service_runtime &runtime);
};