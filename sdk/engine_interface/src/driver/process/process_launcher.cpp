#include "process_launcher.h"
#include "easyvrui/common/require.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace easyvrui
{
    static bool is_environment_name(const wstring &entry, const wstring &name)
    {
        size_t search_start = entry.starts_with(L'=') ? size_t{1u} : size_t{0u};
        size_t separator = entry.find(L'=', search_start);

        if(separator == wstring::npos)
        {
            return false;
        }

        REQUIRE((separator <= static_cast<size_t>(numeric_limits<int32_t>::max())) && (name.size() <= static_cast<size_t>(numeric_limits<int32_t>::max())), error_key_t::process_launch_failed);
        return CompareStringOrdinal(entry.c_str(), static_cast<int32_t>(separator), name.c_str(), static_cast<int32_t>(name.size()), TRUE) == CSTR_EQUAL;
    }

    static vector<wchar_t> build_environment(const vector<pair<wstring, wstring>> &override_list)
    {
        if(override_list.empty())
        {
            return {};
        }

        LPWCH source = GetEnvironmentStringsW();
        REQUIRE(source != nullptr, error_key_t::process_launch_failed);
        unique_ptr<wchar_t, decltype(&FreeEnvironmentStringsW)> current(source, FreeEnvironmentStringsW);
        vector<wstring> entry_list;

        for(const wchar_t *cursor = current.get();*cursor != L'\0';cursor += wcslen(cursor) + size_t{1u})
        {
            wstring entry(cursor);

            bool replaced = any_of(override_list.begin(), override_list.end(), [&entry](const auto &replacement)
            {
                return is_environment_name(entry, replacement.first);
            });

            if(!replaced)
            {
                entry_list.push_back(move(entry));
            }
        }

        for(size_t index = 0u;index < override_list.size();index++)
        {
            const auto &[name, value] = override_list[index];
            REQUIRE(((!name.empty() && (name.find(L'=') == wstring::npos)) && (name.find(L'\0') == wstring::npos)) && (value.find(L'\0') == wstring::npos), error_key_t::process_launch_failed);

            for(size_t previous = 0u;previous < index;previous++)
            {
                REQUIRE(!is_environment_name(override_list[previous].first + L"=", name), error_key_t::process_launch_failed);
            }

            entry_list.push_back((name + L"=") + value);
        }

        sort(entry_list.begin(), entry_list.end(), [](const wstring &left, const wstring &right)
        {
            return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
        });

        vector<wchar_t> result;

        for(const wstring &entry : entry_list)
        {
            result.insert(result.end(), entry.begin(), entry.end());
            result.push_back(L'\0');
        }

        result.push_back(L'\0');

        if(result.size() == 1u)
        {
            result.push_back(L'\0');
        }

        return result;
    }

    static wstring quote_argument(const wstring &argument)
    {
        wstring result(1u, L'"');
        size_t backslash_count = 0u;

        for(wchar_t character : argument)
        {
            if(character == L'\\')
            {
                backslash_count++;
                continue;
            }

            result.append(backslash_count, L'\\');

            if(character == L'"')
            {
                result.append(backslash_count, L'\\');
                result += L'\\';
            }

            backslash_count = 0u;
            result += character;
        }

        result.append(backslash_count, L'\\');
        result.append(backslash_count, L'\\');
        result += L'"';
        return result;
    }

    uint32_t launch_process(const filesystem::path &executable, const vector<u32string> &argument_list, const process_launch_option_t &option)
    {
        wstring program = executable.native();
        vector<string> failure_argument_list{convert_u32str_to_str(convert_wstr_to_u32str(program)), to_string(ERROR_INVALID_PARAMETER)};
        REQUIRE((!program.empty() && (program.find(L'\0') == wstring::npos)) && (program.find(L'"') == wstring::npos), error_key_t::process_launch_failed, failure_argument_list);
        wstring command = quote_argument(program);

        for(const auto &argument : argument_list)
        {
            REQUIRE(argument.find(U'\0') == u32string::npos, error_key_t::process_launch_failed, failure_argument_list);
            command += L' ';
            command += quote_argument(convert_u32str_to_wstr(argument));
        }

        wstring directory = option.working_directory.empty() ? executable.parent_path().native() : option.working_directory.native();
        REQUIRE(directory.find(L'\0') == wstring::npos, error_key_t::process_launch_failed, failure_argument_list);
        vector<wchar_t> environment = build_environment(option.environment_list);
        STARTUPINFOW startup{};
        startup.cb = static_cast<DWORD>(sizeof(startup));
        PROCESS_INFORMATION child{};
        DWORD creation_flag = CREATE_NO_WINDOW;

        if(!environment.empty())
        {
            creation_flag |= CREATE_UNICODE_ENVIRONMENT;
        }

        if(!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, creation_flag, environment.empty() ? nullptr : environment.data(), directory.empty() ? nullptr : directory.c_str(), &startup, &child))
        {
            fail(error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(program)), to_string(GetLastError())});
        }

        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
        return static_cast<uint32_t>(child.dwProcessId);
    }
}