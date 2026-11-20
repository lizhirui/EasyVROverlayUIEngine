#include "application_environment.h"
#include "easyvrui/common/require.h"
#include "easyvrui/application.h"
#include "common/error.h"
#include <Windows.h>
#include <shellapi.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace easyvrui
{
    wstring get_environment_variable(const wstring &name)
    {
        REQUIRE(!name.empty() && (name.find(L'\0') == wstring::npos), error_key_t::operation_failed);
        uint32_t required = GetEnvironmentVariableW(name.c_str(), nullptr, 0u);

        if(required == 0u)
        {
            return {};
        }

        wstring result;
        result.resize(required);
        uint32_t count = GetEnvironmentVariableW(name.c_str(), result.data(), required);

        if((count == 0u) || (count >= required))
        {
            return {};
        }

        result.resize(count);
        return result;
    }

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

    filesystem::path get_process_image_path()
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
                return filesystem::path(wstring(path_buffer.data(), count));
            }

            REQUIRE(path_buffer.size() <= (path_buffer.max_size() / size_t{2u}), error_key_t::operation_failed);
            path_buffer.resize(path_buffer.size() * size_t{2u});
        }
    }

    filesystem::path get_application_directory()
    {
        return get_process_image_path().parent_path();
    }

    filesystem::path get_framework_directory()
    {
        static constexpr size_t INITIAL_PATH_CAPACITY = 512u;
        HMODULE module = nullptr;
        REQUIRE(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const wchar_t *>(&get_framework_directory), &module) != FALSE, error_key_t::operation_failed);
        std::vector<wchar_t> name(INITIAL_PATH_CAPACITY);

        while(true)
        {
            REQUIRE(name.size() <= static_cast<size_t>(numeric_limits<DWORD>::max()), error_key_t::operation_failed);
            uint32_t count = GetModuleFileNameW(module, name.data(), static_cast<uint32_t>(name.size()));
            REQUIRE(count != 0u, error_key_t::operation_failed);

            if(static_cast<size_t>(count) < name.size())
            {
                return filesystem::path(wstring(name.data(), count)).parent_path();
            }

            REQUIRE(name.size() <= (name.max_size() / size_t{2u}), error_key_t::operation_failed);
            name.resize(name.size() * size_t{2u});
        }
    }

    filesystem::path get_installation_directory(const filesystem::path &directory)
    {
        auto current = directory;

        while(!current.empty())
        {
            if(filesystem::is_regular_file(current / "installation.json") && filesystem::is_regular_file(current / "bin/easyvrui_engine.exe"))
            {
                return current;
            }

            auto parent = current.parent_path();

            if(parent.empty() || (parent == current))
            {
                break;
            }

            current = move(parent);
        }

        return {};
    }
}

string easyvrui::get_preferred_ui_language()
{
    static constexpr wchar_t ENVIRONMENT_NAME[] = L"EASYVRUI_LANGUAGE";
    static constexpr char DEFAULT_LANGUAGE[] = "en";
    wstring language = easyvrui::get_environment_variable(ENVIRONMENT_NAME);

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