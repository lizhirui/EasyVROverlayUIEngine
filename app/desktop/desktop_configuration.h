#pragma once

#include <filesystem>
#include <string>
#include <vector>

class desktop_configuration
{
    private:
        std::filesystem::path configuration_path;
        std::vector<std::filesystem::path> manifest_path_list;

        std::filesystem::path get_configuration_path(const std::filesystem::path &path) const;
        std::filesystem::path find_default_manifest(const std::filesystem::path &directory, const std::filesystem::path &name) const;
        bool is_excluded_manifest(const std::filesystem::path &path) const;
        void write_manifest_path_list(const std::vector<std::filesystem::path> &path_list) const;
        void create_default_file();

    public:
        explicit desktop_configuration(const std::filesystem::path &path = {});
        const std::vector<std::filesystem::path> &get_manifest_path_list() const;
        void reload();
};