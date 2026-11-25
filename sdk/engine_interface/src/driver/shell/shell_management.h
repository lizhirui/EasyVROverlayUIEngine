#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

class drawing_image;

namespace easyvrui
{
    struct system_file_info_t;

    enum class shell_dialog_icon_t
    {
        information,
        warning,
        error,
        question
    };

    struct shell_item_info_t
    {
        std::wstring display_name;
        std::wstring type_name;
        std::shared_ptr<const drawing_image> icon;
        std::u32string network_target;
    };

    struct shell_visibility_t
    {
        bool show_hidden = false;
        bool show_system = false;
    };

    class shell_management
    {
        private:
            class implementation;
            std::unique_ptr<implementation> state;

        public:
            shell_management();
            ~shell_management();
            ENGINE_INTERFACE_API static bool is_server_root(const std::filesystem::path &path);
            ENGINE_INTERFACE_API static std::filesystem::path get_absolute_navigation_path(const std::filesystem::path &path, std::error_code &error);
            static std::filesystem::path get_disk_share_path(const std::filesystem::path &server, uint32_t type, std::wstring_view name);
            ENGINE_INTERFACE_API static std::vector<std::filesystem::path> get_server_share_list(const std::filesystem::path &path, const std::function<bool()> &canceled = {});
            static std::shared_ptr<const drawing_image> get_dialog_icon(shell_dialog_icon_t value, uint32_t size);
            static bool is_remote_icon_path(const std::filesystem::path &path);
            static std::shared_ptr<drawing_image> load_file_icon(const std::filesystem::path &path, uint32_t size, bool directory_hint = false);
            static std::shared_ptr<drawing_image> load_system_file_icon(int32_t index, uint32_t size, bool administrator_badge);
            static system_file_info_t load_system_file_info(const std::filesystem::path &path, bool directory, uint32_t size);
            static void refresh_system_icon_cache();
            static std::shared_ptr<drawing_image> load_default_file_icon(bool directory, bool drive, uint32_t size);
            shell_item_info_t get_item_info(const std::filesystem::path &path, uint32_t icon_size, std::optional<bool> directory_hint = {});
            std::vector<std::filesystem::path> get_place_path_list() const;
            bool is_filename_match(const std::filesystem::path &value, const std::u32string &pattern) const;
            bool is_file_path_valid(const std::filesystem::path &path) const;
            std::wstring get_modified_text(std::filesystem::file_time_type value) const;
            std::wstring get_size_text(uintmax_t value) const;
            shell_visibility_t get_visibility_setting() const;
            bool is_path_visible(const std::filesystem::path &path, const shell_visibility_t &setting) const;
    };
}