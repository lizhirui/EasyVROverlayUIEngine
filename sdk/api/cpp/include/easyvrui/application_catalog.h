#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace easyvrui
{
    enum class application_category_t
    {
        application,
        ime,
        layout,
        desktop
    };

    enum class application_runtime_t
    {
        native,
        python
    };

    struct application_entry_t
    {
        std::u32string id;
        std::u32string name;
        std::filesystem::path icon_path;
        std::vector<uint8_t> icon_data;
        std::filesystem::path executable;
        application_runtime_t runtime = application_runtime_t::native;
        std::filesystem::path script;
        std::vector<std::u32string> argument_list;
        application_category_t category = application_category_t::application;
    };

    struct application_window_t
    {
        uint64_t id = 0u;
        std::u32string name;
        std::u32string title;
        bool visible = false;
    };

    struct application_snapshot_t
    {
        uint64_t session_id = 0u;
        uint32_t process_id = 0u;
        std::u32string name;
        std::vector<application_window_t> window_list;
        uint64_t memory_bytes = 0u;
        double cpu_percent = 0.0;
        double gpu_percent = 0.0;
    };

    ENGINE_INTERFACE_API application_entry_t read_application_entry(const std::filesystem::path &manifest_path, const std::u32string &language = {});
    ENGINE_INTERFACE_API uint32_t launch_application(const std::filesystem::path &manifest_path, const std::vector<std::u32string> &extra_argument_list = {});
    ENGINE_INTERFACE_API std::vector<application_snapshot_t> get_application_snapshot_list();
    ENGINE_INTERFACE_API bool terminate_application(uint64_t session_id);
    ENGINE_INTERFACE_API bool close_application_window(uint64_t session_id, uint64_t window_id);
    ENGINE_INTERFACE_API void request_application_snapshot_list(std::function<void(std::vector<application_snapshot_t>, std::exception_ptr)> completion);
    ENGINE_INTERFACE_API void request_terminate_application(uint64_t session_id, std::function<void(bool, std::exception_ptr)> completion);
    ENGINE_INTERFACE_API void request_close_application_window(uint64_t session_id, uint64_t window_id, std::function<void(bool, std::exception_ptr)> completion);
}