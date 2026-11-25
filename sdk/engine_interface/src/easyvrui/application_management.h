#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class drawing_image;

namespace easyvrui
{
    enum class application_type_t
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
        application_type_t type = application_type_t::application;
        bool run_as_administrator = false;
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
    ENGINE_INTERFACE_API uint32_t launch_application(const std::filesystem::path &manifest_path, const std::vector<std::u32string> &extra_argument_list = {}, bool run_as_administrator = false);
    ENGINE_INTERFACE_API void open_system_path(const std::filesystem::path &path, bool run_as_administrator = false);
    ENGINE_INTERFACE_API bool get_system_path_requires_administrator(const std::filesystem::path &path);
    ENGINE_INTERFACE_API bool get_is_administrator();
    ENGINE_INTERFACE_API std::shared_ptr<drawing_image> get_file_icon(const std::filesystem::path &path, uint32_t size = 48u, bool include_administrator_badge = true);
    ENGINE_INTERFACE_API std::shared_ptr<drawing_image> get_default_file_icon(bool directory, bool drive, uint32_t size, bool administrator_badge = false);
    ENGINE_INTERFACE_API bool get_file_icon_badge(const std::filesystem::path &path);
    ENGINE_INTERFACE_API bool get_has_individual_file_icon(const std::filesystem::path &path);

    struct system_file_info_t
    {
        std::wstring type_name;
        std::shared_ptr<drawing_image> icon;
    };

    ENGINE_INTERFACE_API std::shared_ptr<drawing_image> get_system_file_icon(int32_t index, uint32_t size, bool administrator_badge = false);
    ENGINE_INTERFACE_API system_file_info_t get_system_file_info(const std::filesystem::path &path, bool directory, uint32_t size);
    ENGINE_INTERFACE_API void refresh_system_icon_cache();
    ENGINE_INTERFACE_API std::vector<application_snapshot_t> get_application_snapshot_list();
    ENGINE_INTERFACE_API bool terminate_application(uint64_t session_id);
    ENGINE_INTERFACE_API bool close_application_window(uint64_t session_id, uint64_t window_id);
    ENGINE_INTERFACE_API void request_application_snapshot_list(std::function<void(std::vector<application_snapshot_t>, std::exception_ptr)> completion);
    ENGINE_INTERFACE_API void request_terminate_application(uint64_t session_id, std::function<void(bool, std::exception_ptr)> completion);
    ENGINE_INTERFACE_API void request_close_application_window(uint64_t session_id, uint64_t window_id, std::function<void(bool, std::exception_ptr)> completion);
}