#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

class desktop_configuration
{
    private:
        std::filesystem::path user_path;
        std::filesystem::path system_path;
        std::vector<std::filesystem::path> manifest_path_list;

        static std::filesystem::path get_user_path(const std::filesystem::path &path);
        static std::vector<std::filesystem::path> read_manifest_path_list(const std::filesystem::path &path);
        static std::optional<std::u32string> get_application_id(const std::filesystem::path &path);
        void write_user_manifest_path_list(const std::vector<std::filesystem::path> &path_list) const;

    public:
        explicit desktop_configuration(const std::filesystem::path &user = {}, const std::filesystem::path &system = {});
        const std::vector<std::filesystem::path> &get_manifest_path_list() const;
        bool add_user_manifest(const std::filesystem::path &path);
        bool remove_user_manifest(const std::filesystem::path &path);
        void reload();
};