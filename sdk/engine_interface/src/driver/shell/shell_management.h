#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class drawing_image;

namespace easyvrui
{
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
            static std::shared_ptr<const drawing_image> get_dialog_icon(shell_dialog_icon_t value, uint32_t size);
            static bool is_remote_icon_path(const std::filesystem::path &path);
            static std::shared_ptr<drawing_image> load_file_icon(const std::filesystem::path &path, uint32_t size, bool directory_hint = false);
            static std::shared_ptr<drawing_image> load_default_file_icon(bool directory, bool drive, uint32_t size);
            shell_item_info_t get_item_info(const std::filesystem::path &path, uint32_t icon_size, bool directory_hint = false);
            std::optional<shell_item_info_t> get_cached_item_info(const std::filesystem::path &path, uint32_t icon_size);
            void clear_item_cache();
            std::vector<std::filesystem::path> get_place_path_list() const;
            bool is_filename_match(const std::filesystem::path &value, const std::u32string &pattern) const;
            bool is_file_path_valid(const std::filesystem::path &path) const;
            std::wstring get_modified_text(std::filesystem::file_time_type value) const;
            std::wstring get_size_text(uintmax_t value) const;
            shell_visibility_t get_visibility_setting() const;
            bool is_path_visible(const std::filesystem::path &path, const shell_visibility_t &setting) const;
    };
}