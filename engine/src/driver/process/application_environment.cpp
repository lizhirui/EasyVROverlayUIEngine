#include "application_environment.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <system_error>
#include <vector>

using namespace std;

static constexpr size_t INITIAL_PATH_CAPACITY = 260u;
static constexpr size_t PATH_CAPACITY_GROWTH = 2u;
static constexpr wchar_t LANGUAGE_ENVIRONMENT_NAME[] = L"EASYVRUI_LANGUAGE";
static constexpr wchar_t PYTHON_EXECUTABLE_NAME[] = L"python.exe";
static constexpr wchar_t PATH_ENVIRONMENT_NAME[] = L"PATH";

uint32_t get_current_process_id()
{
    return GetCurrentProcessId();
}

void write_configuration_file(const filesystem::path &path, const string &text)
{
    auto encoded_path = path.u8string();
    const string PATH_TEXT(reinterpret_cast<const char *>(encoded_path.data()), encoded_path.size());
    error_code error;

    if(!path.parent_path().empty())
    {
        filesystem::create_directories(path.parent_path(), error);
        REQUIRE(!error, error_key_t::configuration_write_failed, PATH_TEXT);
    }

    filesystem::path temporary = path;
    temporary += L".tmp." + to_wstring(GetCurrentProcessId());

    try
    {
        ofstream output(temporary, ios::binary | ios::trunc);
        REQUIRE(output.is_open(), error_key_t::configuration_write_failed, PATH_TEXT);
        size_t offset = 0u;

        while(offset < text.size())
        {
            size_t count = min(text.size() - offset, static_cast<size_t>(numeric_limits<streamsize>::max()));
            output.write(text.data() + offset, static_cast<streamsize>(count));
            REQUIRE(output.good(), error_key_t::configuration_write_failed, PATH_TEXT);
            offset += count;
        }

        output.flush();
        REQUIRE(output.good(), error_key_t::configuration_write_failed, PATH_TEXT);
        output.close();
        REQUIRE(!output.fail(), error_key_t::configuration_write_failed, PATH_TEXT);
        REQUIRE(MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE, error_key_t::configuration_write_failed, PATH_TEXT);
    }
    catch(...)
    {
        filesystem::remove(temporary, error);
        throw;
    }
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

wstring get_environment_value(const wstring &name)
{
    REQUIRE((!name.empty() && (name.find(L'=') == wstring::npos)) && (name.find(L'\0') == wstring::npos), error_key_t::process_launch_failed);
    DWORD required = GetEnvironmentVariableW(name.c_str(), nullptr, 0u);

    if(required == 0u)
    {
        return {};
    }

    wstring value(static_cast<size_t>(required), L'\0');
    DWORD length = GetEnvironmentVariableW(name.c_str(), value.data(), required);
    REQUIRE((length > 0u) && (length < required), error_key_t::process_launch_failed);
    value.resize(static_cast<size_t>(length));
    return value;
}

filesystem::path get_python_executable()
{
    wstring search_path = get_environment_value(PATH_ENVIRONMENT_NAME);
    const wchar_t *path = search_path.empty() ? nullptr : search_path.c_str();
    DWORD required = SearchPathW(path, PYTHON_EXECUTABLE_NAME, nullptr, 0u, nullptr, nullptr);
    REQUIRE(required > 0u, error_key_t::process_launch_failed);
    vector<wchar_t> buffer(static_cast<size_t>(required));
    DWORD length = SearchPathW(path, PYTHON_EXECUTABLE_NAME, nullptr, required, buffer.data(), nullptr);
    REQUIRE((length > 0u) && (length < required), error_key_t::process_launch_failed);
    filesystem::path executable(wstring(buffer.data(), static_cast<size_t>(length)));
    REQUIRE(filesystem::is_regular_file(executable), error_key_t::process_launch_failed);
    return executable;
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