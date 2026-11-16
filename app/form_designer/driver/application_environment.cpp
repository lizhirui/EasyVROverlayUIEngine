#include "application_environment.h"
#include <Windows.h>
#include <cstdint>
#include <filesystem>
#include <string>

using namespace std;

wstring application_environment::get_environment_variable(const wchar_t *name)
{
    uint32_t capacity = static_cast<uint32_t>(GetEnvironmentVariableW(name, nullptr, 0u));

    while(capacity > 0u)
    {
        wstring value(capacity, L'\0');
        uint32_t count = static_cast<uint32_t>(GetEnvironmentVariableW(name, value.data(), static_cast<DWORD>(capacity)));

        if(count == 0u)
        {
            return {};
        }

        if(count < capacity)
        {
            value.resize(count);
            return value;
        }

        capacity = count;
    }

    return {};
}

filesystem::path application_environment::get_user_directory()
{
    auto value = get_environment_variable(USER_PROFILE_ENVIRONMENT);

    if(value.empty())
    {
        value = get_environment_variable(HOME_ENVIRONMENT);
    }

    return filesystem::path(value);
}