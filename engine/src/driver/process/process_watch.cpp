#include "process_watch.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <cstddef>
#include <cstdint>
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
        static constexpr uint32_t FILETIME_HIGH_PART_SHIFT = 32u;
        static constexpr uint32_t INITIAL_IMAGE_PATH_CAPACITY = 256u;
        static constexpr uint32_t CHILD_TERMINATION_CODE = 1u;
        HANDLE handle = nullptr;
        uint32_t process_id = 0u;
        uint64_t created = 0u;
        bool owned = false;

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

        implementation(const filesystem::path &executable, const vector<u32string> &argument_list)
        {
            REQUIRE(executable.native().find(L'\0') == wstring::npos, error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(executable.native())), to_string(ERROR_INVALID_PARAMETER)});
            wstring command = quote_argument(executable.native());

            for(const auto &argument : argument_list)
            {
                REQUIRE(argument.find(U'\0') == u32string::npos, error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(executable.native())), to_string(ERROR_INVALID_PARAMETER)});
                command += L' ';
                command += quote_argument(convert_u32str_to_wstr(argument));
            }

            STARTUPINFOW startup{};
            startup.cb = static_cast<DWORD>(sizeof(startup));
            PROCESS_INFORMATION child{};
            wstring directory = executable.parent_path().native();

            if(!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, directory.empty() ? nullptr : directory.c_str(), &startup, &child))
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

        bool terminate() noexcept
        {
            if(!owned)
            {
                return false;
            }

            return !is_alive() || (TerminateProcess(handle, CHILD_TERMINATION_CODE) != FALSE);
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
                terminate();
                CloseHandle(handle);
            }
        }
};

process_watch::process_watch(uint32_t pid) : state(make_unique<implementation>(pid))
{
}

process_watch::process_watch(const filesystem::path &executable, const vector<u32string> &argument_list) : state(make_unique<implementation>(executable, argument_list))
{
}

process_watch::~process_watch() = default;

bool process_watch::is_alive() const
{
    return state->is_alive();
}

bool process_watch::terminate() noexcept
{
    return state->terminate();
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