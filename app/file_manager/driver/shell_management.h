#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

class drawing_image;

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
        void clear_item_cache();
        std::shared_ptr<const drawing_image> get_default_icon(bool directory, bool drive, uint32_t icon_size);
        shell_item_info_t get_item_info(const std::filesystem::path &path, uint32_t icon_size, bool directory = false);
        std::optional<shell_item_info_t> get_cached_item_info(const std::filesystem::path &path, uint32_t icon_size);
        shell_visibility_t get_visibility_setting() const;
        bool is_path_visible(const std::filesystem::path &path, const shell_visibility_t &setting) const;
};