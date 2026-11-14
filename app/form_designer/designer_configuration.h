#pragma once

#include <filesystem>

class designer_configuration
{
    private:
        static constexpr char CONFIG_KEY_LAST_DIRECTORY[] = "last_directory";
        static constexpr wchar_t USER_PROFILE_ENVIRONMENT[] = L"USERPROFILE";
        static constexpr wchar_t HOME_ENVIRONMENT[] = L"HOME";
        static constexpr char CONFIG_ROOT_DIRECTORY[] = "easyvr";
        static constexpr char CONFIG_APP_DIRECTORY[] = "form_designer";
        static constexpr char CONFIG_FILE_NAME[] = "config.json";
        std::filesystem::path config_path;
        std::filesystem::path last_directory;

        static std::filesystem::path get_default_path();
        void load_configuration();

    public:
        explicit designer_configuration(const std::filesystem::path &path = {});
        const std::filesystem::path &get_last_directory() const;
        bool set_last_directory(const std::filesystem::path &path);
};