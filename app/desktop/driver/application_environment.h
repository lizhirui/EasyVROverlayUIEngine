#pragma once

#include <filesystem>
#include <string>

class application_environment
{
    private:
        static constexpr wchar_t USER_PROFILE_ENVIRONMENT[] = L"USERPROFILE";
        static constexpr wchar_t HOME_ENVIRONMENT[] = L"HOME";

        static std::wstring get_environment_variable(const wchar_t *name);

    public:
        static std::filesystem::path get_user_directory();
};