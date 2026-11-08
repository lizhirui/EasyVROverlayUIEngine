#include "application_environment.h"
#include "common/error.h"
#include <Windows.h>
#include <shellapi.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace std;

string get_preferred_ui_language()
{
    static constexpr wchar_t ENVIRONMENT_NAME[] = L"EASYVR_LANGUAGE";
    static constexpr char DEFAULT_LANGUAGE[] = "en";
    wstring language;
    uint32_t environment_size = GetEnvironmentVariableW(ENVIRONMENT_NAME, nullptr, 0u);

    if(environment_size > 0u)
    {
        language.resize(environment_size);
        uint32_t count = GetEnvironmentVariableW(ENVIRONMENT_NAME, language.data(), environment_size);

        if((count > 0u) && (count < environment_size))
        {
            language.resize(count);
        }
        else
        {
            language.clear();
        }
    }

    if(language.empty())
    {
        ULONG count = 0u;
        ULONG size = 0u;
        GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size);

        if(size > 0u)
        {
            vector<wchar_t> name_buffer(size);

            if((GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, name_buffer.data(), &size) != FALSE) && (count > 0u))
            {
                language.assign(name_buffer.data());
            }
        }
    }

    if(language.empty())
    {
        return DEFAULT_LANGUAGE;
    }

    int32_t count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, language.c_str(), -1, nullptr, 0, nullptr, nullptr);

    if(count <= 0)
    {
        return DEFAULT_LANGUAGE;
    }

    string result(static_cast<size_t>(count), '\0');

    if(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, language.c_str(), -1, result.data(), count, nullptr, nullptr) != count)
    {
        return DEFAULT_LANGUAGE;
    }

    result.pop_back();
    return result;
}

namespace easyvr
{
    vector<wstring> get_command_argument_list()
    {
        int32_t count = 0;
        unique_ptr<wchar_t *, decltype(&LocalFree)> argument(CommandLineToArgvW(GetCommandLineW(), &count), &LocalFree);
        REQUIRE((argument != nullptr) && (count > 0), error_key_t::operation_failed);
        vector<wstring> result;

        for(int32_t index = 1;index < count;index++)
        {
            result.emplace_back(argument.get()[index]);
        }

        return result;
    }

    filesystem::path get_application_directory()
    {
        static constexpr size_t INITIAL_PATH_CAPACITY = 512u;
        vector<wchar_t> path_buffer(INITIAL_PATH_CAPACITY);

        while(true)
        {
            REQUIRE(path_buffer.size() <= static_cast<size_t>(numeric_limits<DWORD>::max()), error_key_t::operation_failed);
            DWORD count = GetModuleFileNameW(nullptr, path_buffer.data(), static_cast<DWORD>(path_buffer.size()));
            REQUIRE(count != 0u, error_key_t::operation_failed);

            if(static_cast<size_t>(count) < path_buffer.size())
            {
                return filesystem::path(wstring(path_buffer.data(), count)).parent_path();
            }

            REQUIRE(path_buffer.size() <= (path_buffer.max_size() / size_t{2u}), error_key_t::operation_failed);
            path_buffer.resize(path_buffer.size() * size_t{2u});
        }
    }

    std::filesystem::path get_framework_resource_directory()
    {
        static constexpr size_t INITIAL_PATH_CAPACITY = 512u;
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const wchar_t *>(&get_framework_resource_directory), &module);
        std::vector<wchar_t> name(INITIAL_PATH_CAPACITY);

        while(true)
        {
            uint32_t count = GetModuleFileNameW(module, name.data(), static_cast<uint32_t>(name.size()));

            if(count == 0u)
            {
                break;
            }

            if(static_cast<size_t>(count) < name.size())
            {
                auto directory = std::filesystem::path(std::wstring(name.data(), count)).parent_path() / "languages";

                if(std::filesystem::is_directory(directory))
                {
                    return directory;
                }

                break;
            }

            name.resize(name.size() * size_t{2u});
        }

        return std::filesystem::path(ENGINE_INTERFACE_RESOURCE_DIRECTORY);
    }
}