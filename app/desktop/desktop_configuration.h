#pragma once

#include "desktop_language.h"
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

class desktop_configuration
{
    private:
        std::filesystem::path user_path;
        std::filesystem::path system_path;
        std::u32string user_load_error;
        std::vector<std::filesystem::path> manifest_path_list;
        std::set<std::filesystem::path> user_manifest_path_set;

        static std::filesystem::path get_user_path(const std::filesystem::path &path);
        static std::vector<std::filesystem::path> read_manifest_path_list(const std::filesystem::path &path);
        static std::optional<std::u32string> get_application_id(const std::filesystem::path &path);
        static std::optional<std::u32string> get_application_id(const std::filesystem::path &path, desktop_text_key_t *failure);
        static bool matches_manifest(const std::filesystem::path &manifest, const std::filesystem::path &target, const std::optional<std::u32string> &id);
        void write_user_manifest_path_list(const std::vector<std::filesystem::path> &path_list) const;

    public:
        explicit desktop_configuration(const std::filesystem::path &user = {}, const std::filesystem::path &system = {}, bool load_on_start = true);
        const std::vector<std::filesystem::path> &get_manifest_path_list() const;
        std::u32string take_user_load_error();
        bool is_user_manifest(const std::filesystem::path &path) const;
        static std::optional<desktop_text_key_t> get_manifest_error(const std::filesystem::path &path);
        bool add_user_manifest(const std::filesystem::path &path, desktop_text_key_t *failure = nullptr);
        bool remove_user_manifest(const std::filesystem::path &path);
        void reload();
};