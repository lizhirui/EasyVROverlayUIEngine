#include "application_environment.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace std;

static constexpr size_t INITIAL_PATH_CAPACITY = 260u;
static constexpr size_t PATH_CAPACITY_GROWTH = 2u;
static constexpr wchar_t LANGUAGE_ENVIRONMENT_NAME[] = L"EASYVR_LANGUAGE";

uint32_t get_current_process_id()
{
    return GetCurrentProcessId();
}

filesystem::path get_application_path()
{
    vector<wchar_t> buffer(INITIAL_PATH_CAPACITY);

    for(;;)
    {
        DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        REQUIRE(length != 0u, error_key_t::executable_location_failed);

        if(static_cast<size_t>(length) < buffer.size())
        {
            return filesystem::path(wstring(buffer.data(), length));
        }

        buffer.resize(buffer.size() * PATH_CAPACITY_GROWTH);
    }
}

filesystem::path get_application_directory()
{
    return get_application_path().parent_path();
}

u32string get_preferred_language()
{
    DWORD override_size = GetEnvironmentVariableW(LANGUAGE_ENVIRONMENT_NAME, nullptr, 0u);

    if(override_size > 0u)
    {
        wstring override_value(override_size, L'\0');
        DWORD length = GetEnvironmentVariableW(LANGUAGE_ENVIRONMENT_NAME, override_value.data(), override_size);

        if((length > 0u) && (length < override_size))
        {
            override_value.resize(length);
            return convert_wstr_to_u32str(override_value);
        }
    }

    ULONG count = 0u;
    ULONG size = 0u;
    GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size);

    if(size > 0u)
    {
        vector<wchar_t> language_name_buffer(size);

        if(GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, language_name_buffer.data(), &size) && (count > 0u))
        {
            return convert_wstr_to_u32str(wstring(language_name_buffer.data()));
        }
    }

    array<wchar_t, LOCALE_NAME_MAX_LENGTH> locale{};

    if(GetUserDefaultLocaleName(locale.data(), static_cast<int32_t>(locale.size())) > 0)
    {
        return convert_wstr_to_u32str(locale.data());
    }

    return U"en";
}