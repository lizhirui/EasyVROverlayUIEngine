#include "process_watch.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <shellapi.h>
#include <TlHelp32.h>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <exception>

using namespace std;

class process_watch::implementation
{
    private:
        using token_ptr = unique_ptr<void, decltype([](HANDLE value)
        {
            CloseHandle(value);
        })>;

        static DWORD get_token_integrity(HANDLE token)
        {
            DWORD extent = 0u;
            GetTokenInformation(token, TokenIntegrityLevel, nullptr, 0u, &extent);
            REQUIRE(extent >= sizeof(TOKEN_MANDATORY_LABEL), error_key_t::process_launch_failed);
            vector<uint8_t> storage(extent);
            REQUIRE(GetTokenInformation(token, TokenIntegrityLevel, storage.data(), extent, &extent) != FALSE, error_key_t::process_launch_failed);
            auto sid = reinterpret_cast<const TOKEN_MANDATORY_LABEL *>(storage.data())->Label.Sid;
            return *GetSidSubAuthority(sid, static_cast<DWORD>(*GetSidSubAuthorityCount(sid)) - 1u);
        }

        static token_ptr duplicate_primary_token(HANDLE source)
        {
            static constexpr DWORD PRIMARY_TOKEN_ACCESS = (((TOKEN_ASSIGN_PRIMARY | TOKEN_DUPLICATE) | TOKEN_QUERY) | TOKEN_ADJUST_DEFAULT) | TOKEN_ADJUST_SESSIONID;
            HANDLE primary = nullptr;

            if(DuplicateTokenEx(source, PRIMARY_TOKEN_ACCESS, nullptr, SecurityImpersonation, TokenPrimary, &primary) == FALSE)
            {
                return {};
            }

            return token_ptr(primary);
        }

        static token_ptr get_standard_token(HANDLE current)
        {
            TOKEN_LINKED_TOKEN link{};
            DWORD extent = 0u;

            if(GetTokenInformation(current, TokenLinkedToken, &link, sizeof(link), &extent))
            {
                token_ptr limited(link.LinkedToken);

                if(get_token_integrity(limited.get()) == SECURITY_MANDATORY_MEDIUM_RID)
                {
                    if(auto primary = duplicate_primary_token(limited.get()))
                    {
                        return primary;
                    }
                }
            }

            HWND shell = GetShellWindow();
            DWORD process_id = 0u;
            REQUIRE(shell && (GetWindowThreadProcessId(shell, &process_id) != 0u), error_key_t::process_launch_failed);
            token_ptr process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id));
            HANDLE token = nullptr;
            REQUIRE(process && OpenProcessToken(process.get(), TOKEN_QUERY | TOKEN_DUPLICATE, &token), error_key_t::process_launch_failed);
            token_ptr shell_token(token);
            REQUIRE(get_token_integrity(shell_token.get()) == SECURITY_MANDATORY_MEDIUM_RID, error_key_t::process_launch_failed);
            auto primary = duplicate_primary_token(shell_token.get());
            REQUIRE(static_cast<bool>(primary), error_key_t::process_launch_failed);
            return primary;
        }

        static constexpr uint32_t FILETIME_HIGH_PART_SHIFT = 32u;
        static constexpr uint32_t INITIAL_IMAGE_PATH_CAPACITY = 256u;
        static constexpr uint32_t CHILD_TERMINATION_CODE = 1u;
        static constexpr DWORD MAXIMUM_WAIT_MILLISECOND = INFINITE - 1u;
        static constexpr chrono::milliseconds TERMINATION_TIMEOUT{5000};
        HANDLE handle = nullptr;
        uint32_t process_id = 0u;
        uint64_t created = 0u;
        bool owned = false;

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

            for(const auto &[name, value] : override_list)
            {
                REQUIRE(((!name.empty() && (name.find(L'=') == wstring::npos)) && (name.find(L'\0') == wstring::npos)) && (value.find(L'\0') == wstring::npos), error_key_t::process_launch_failed);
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

        void read_identity()
        {
            FILETIME begin{};
            FILETIME end{};
            FILETIME kernel{};
            FILETIME user{};

            if(!GetProcessTimes(handle, &begin, &end, &kernel, &user))
            {
                if(owned)
                {
                    TerminateProcess(handle, CHILD_TERMINATION_CODE);
                }

                CloseHandle(handle);
                handle = nullptr;
                fail(error_key_t::client_process_identity_failed);
            }

            created = (static_cast<uint64_t>(begin.dwHighDateTime) << FILETIME_HIGH_PART_SHIFT) | static_cast<uint64_t>(begin.dwLowDateTime);
        }

    public:
        explicit implementation(uint32_t pid) : process_id(pid)
        {
            handle = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            REQUIRE(handle != nullptr, error_key_t::client_process_verification_failed);
            read_identity();
        }

        implementation(const filesystem::path &executable, const vector<u32string> &argument_list, const process_launch_option_t &option)
        {
            REQUIRE(executable.native().find(L'\0') == wstring::npos, error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(executable.native())), to_string(ERROR_INVALID_PARAMETER)});
            REQUIRE(option.working_directory.native().find(L'\0') == wstring::npos, error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(executable.native())), to_string(ERROR_INVALID_PARAMETER)});
            HANDLE raw = nullptr;
            REQUIRE(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw) != FALSE, error_key_t::process_launch_failed);
            token_ptr current(raw);
            bool elevated = get_token_integrity(current.get()) >= SECURITY_MANDATORY_HIGH_RID;
            wstring command = quote_argument(executable.native());
            size_t argument_offset = command.size() + 1u;

            for(const auto &argument : argument_list)
            {
                REQUIRE(argument.find(U'\0') == u32string::npos, error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(executable.native())), to_string(ERROR_INVALID_PARAMETER)});
                command += L' ';
                command += quote_argument(convert_u32str_to_wstr(argument));
            }

            STARTUPINFOW startup{};
            startup.cb = static_cast<DWORD>(sizeof(startup));
            PROCESS_INFORMATION child{};
            wstring directory = option.working_directory.empty() ? executable.parent_path().native() : option.working_directory.native();

            if(option.run_as_administrator && !elevated)
            {
                if(!option.allow_elevation_prompt)
                {
                    return;
                }

                REQUIRE(executable.is_absolute() && option.environment_list.empty(), error_key_t::process_launch_failed);
                SHELLEXECUTEINFOW launch{};
                launch.cbSize = sizeof(launch);
                launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
                launch.lpVerb = L"runas";
                launch.lpFile = executable.c_str();
                launch.lpParameters = (command.size() >= argument_offset) ? (command.c_str() + argument_offset) : nullptr;
                launch.lpDirectory = directory.empty() ? nullptr : directory.c_str();
                launch.nShow = SW_HIDE;

                if(!ShellExecuteExW(&launch) || (launch.hProcess == nullptr))
                {
                    fail(error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(executable.u32string()), to_string(GetLastError())});
                }

                handle = launch.hProcess;
                owned = true;
                process_id = static_cast<uint32_t>(GetProcessId(handle));
                read_identity();
                return;
            }

            vector<wchar_t> environment = build_environment(option.environment_list);
            DWORD creation_flag = CREATE_NO_WINDOW;

            if(!environment.empty())
            {
                creation_flag |= CREATE_UNICODE_ENVIRONMENT;
            }

            BOOL started = FALSE;

            if(elevated && !option.run_as_administrator)
            {
                auto primary = get_standard_token(current.get());
                started = CreateProcessWithTokenW(primary.get(), 0u, executable.c_str(), command.data(), creation_flag, environment.empty() ? nullptr : environment.data(), directory.empty() ? nullptr : directory.c_str(), &startup, &child);
            }
            else
            {
                started = CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, creation_flag, environment.empty() ? nullptr : environment.data(), directory.empty() ? nullptr : directory.c_str(), &startup, &child);
            }

            if(!started)
            {
                uint32_t error = GetLastError();
                fail(error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(executable.native())), to_string(error)});
            }

            handle = child.hProcess;
            process_id = static_cast<uint32_t>(child.dwProcessId);
            owned = true;
            CloseHandle(child.hThread);
            read_identity();
        }

        bool is_alive() const
        {
            return (handle != nullptr) && (WaitForSingleObject(handle, 0u) == WAIT_TIMEOUT);
        }

        bool request_termination() noexcept
        {
            if(!owned)
            {
                return false;
            }

            if(!is_alive())
            {
                return true;
            }

            return TerminateProcess(handle, CHILD_TERMINATION_CODE) != FALSE;
        }

        bool wait_for_exit(chrono::milliseconds timeout) const noexcept
        {
            if(handle == nullptr)
            {
                return true;
            }

            int64_t timeout_count = timeout.count();
            DWORD timeout_millisecond = 0u;

            if(timeout_count > 0)
            {
                timeout_millisecond = (timeout_count >= static_cast<int64_t>(MAXIMUM_WAIT_MILLISECOND)) ? MAXIMUM_WAIT_MILLISECOND : static_cast<DWORD>(timeout_count);
            }

            return WaitForSingleObject(handle, timeout_millisecond) == WAIT_OBJECT_0;
        }

        bool terminate() noexcept
        {
            return request_termination() && wait_for_exit(TERMINATION_TIMEOUT);
        }

        filesystem::path get_executable_path() const
        {
            uint32_t capacity = INITIAL_IMAGE_PATH_CAPACITY;

            for(;;)
            {
                wstring buffer(static_cast<size_t>(capacity), L'\0');
                DWORD length = static_cast<DWORD>(capacity);

                if(QueryFullProcessImageNameW(handle, 0u, buffer.data(), &length))
                {
                    buffer.resize(static_cast<size_t>(length));
                    return filesystem::path(buffer);
                }

                REQUIRE((GetLastError() == ERROR_INSUFFICIENT_BUFFER) && (capacity <= (numeric_limits<uint32_t>::max() / uint32_t{2u})), error_key_t::client_process_identity_failed);
                capacity += capacity;
            }
        }

        uint32_t get_pid() const
        {
            return process_id;
        }

        uint64_t get_creation_time() const
        {
            return created;
        }

        ~implementation()
        {
            if(handle != nullptr)
            {
                request_termination();
                CloseHandle(handle);
            }
        }
};

process_watch::process_watch(uint32_t pid) : state(make_unique<implementation>(pid))
{
}

process_watch::process_watch(const filesystem::path &executable, const vector<u32string> &argument_list, const process_launch_option_t &option) : state(make_unique<implementation>(executable, argument_list, option))
{
}

process_watch::~process_watch() = default;

bool process_watch::is_alive() const
{
    return state->is_alive();
}

bool process_watch::wait_for_exit(chrono::milliseconds timeout) const noexcept
{
    return state->wait_for_exit(timeout);
}

bool process_watch::terminate() noexcept
{
    return state->terminate();
}

bool process_watch::request_termination() noexcept
{
    return state->request_termination();
}

filesystem::path process_watch::get_executable_path() const
{
    return state->get_executable_path();
}

uint32_t process_watch::get_pid() const
{
    return state->get_pid();
}

uint64_t process_watch::get_creation_time() const
{
    return state->get_creation_time();
}

void process_watch::stop_existing_instance_list(const filesystem::path &binary, uint32_t session)
{
    using handle_ptr = unique_ptr<void, decltype([](HANDLE value)
    {
        CloseHandle(value);
    })>;

    static constexpr DWORD STOP_TIMEOUT = 8000u;
    REQUIRE(binary.is_absolute(), error_key_t::client_process_verification_failed);
    auto expected = binary.lexically_normal().make_preferred();
    auto name = expected.filename();
    HANDLE raw = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0u);
    REQUIRE(raw != INVALID_HANDLE_VALUE, error_key_t::client_process_verification_failed);
    handle_ptr snapshot(raw);
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    for(BOOL found = Process32FirstW(snapshot.get(), &entry);found;found = Process32NextW(snapshot.get(), &entry))
    {
        if((entry.th32ProcessID == GetCurrentProcessId()) || (CompareStringOrdinal(entry.szExeFile, -1, name.c_str(), -1, TRUE) != CSTR_EQUAL))
        {
            continue;
        }

        DWORD current_session = 0u;
        handle_ptr target(OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, entry.th32ProcessID));

        if(!target || (!ProcessIdToSessionId(entry.th32ProcessID, &current_session) || (current_session != session)))
        {
            continue;
        }

        wstring path(expected.native().size() + 1u, L'\0');
        DWORD extent = static_cast<DWORD>(path.size());

        if(!QueryFullProcessImageNameW(target.get(), 0u, path.data(), &extent))
        {
            continue;
        }

        path.resize(extent);

        if((CompareStringOrdinal(path.c_str(), -1, expected.c_str(), -1, TRUE) == CSTR_EQUAL) && (WaitForSingleObject(target.get(), 0u) == WAIT_TIMEOUT))
        {
            if(!TerminateProcess(target.get(), ERROR_PROCESS_ABORTED))
            {
                REQUIRE(WaitForSingleObject(target.get(), 0u) == WAIT_OBJECT_0, error_key_t::client_process_verification_failed);
            }

            REQUIRE(WaitForSingleObject(target.get(), STOP_TIMEOUT) == WAIT_OBJECT_0, error_key_t::client_process_verification_failed);
        }
    }
}