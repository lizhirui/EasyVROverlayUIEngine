#include "volume_query.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <stop_token>
#include <string>
#include <vector>

using namespace std;

class volume_query::implementation
{
    private:
        static constexpr uint32_t PACKET_SIGNATURE = 0x56514c31u;
        static constexpr size_t LABEL_CAPACITY = static_cast<size_t>(MAX_PATH) + size_t{1u};
        static constexpr DWORD PIPE_CAPACITY = 4096u;
        static constexpr DWORD POLL_MILLISECONDS = 10u;
        static constexpr chrono::seconds QUERY_TIMEOUT{2};

        enum class query_status_t : uint32_t
        {
            unavailable,
            available,
            failed
        };

        struct reply_t
        {
            uint32_t signature = PACKET_SIGNATURE;
            query_status_t status = query_status_t::failed;
            uint64_t total_byte_count = 0u;
            uint64_t free_byte_count = 0u;
            array<wchar_t, LABEL_CAPACITY> label{};
        };

        HANDLE pipe_read = nullptr;
        HANDLE pipe_write = nullptr;
        HANDLE job = nullptr;
        PROCESS_INFORMATION process{};
        vector<uint8_t> attribute_buffer;
        LPPROC_THREAD_ATTRIBUTE_LIST attribute_list = nullptr;
        bool assigned = false;

        static_assert(sizeof(reply_t) <= PIPE_CAPACITY);

        static wstring get_quoted_argument(const wstring &value)
        {
            wstring result = L"\"";
            size_t slash_count = 0u;

            for(wchar_t character : value)
            {
                if(character == L'\\')
                {
                    slash_count++;
                    continue;
                }

                if(character == L'\"')
                {
                    result.append((slash_count * size_t{2u}) + size_t{1u}, L'\\');
                }
                else
                {
                    result.append(slash_count, L'\\');
                }

                slash_count = 0u;
                result.push_back(character);
            }

            result.append(slash_count * size_t{2u}, L'\\');
            result.push_back(L'\"');
            return result;
        }

        bool initialize_channel()
        {
            SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};

            if(CreatePipe(&pipe_read, &pipe_write, &security, PIPE_CAPACITY) == FALSE)
            {
                return false;
            }

            if(SetHandleInformation(pipe_read, HANDLE_FLAG_INHERIT, 0u) == FALSE)
            {
                return false;
            }

            job = CreateJobObjectW(nullptr, nullptr);

            if(job == nullptr)
            {
                return false;
            }

            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
            limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

            if(SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limit, sizeof(limit)) == FALSE)
            {
                return false;
            }

            SIZE_T attribute_size = 0u;
            InitializeProcThreadAttributeList(nullptr, 1u, 0u, &attribute_size);

            if(attribute_size == 0u)
            {
                return false;
            }

            attribute_buffer.resize(attribute_size);
            auto *candidate = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_buffer.data());

            if(InitializeProcThreadAttributeList(candidate, 1u, 0u, &attribute_size) == FALSE)
            {
                return false;
            }

            attribute_list = candidate;
            return UpdateProcThreadAttribute(attribute_list, 0u, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &pipe_write, sizeof(pipe_write), nullptr, nullptr) != FALSE;
        }

        bool start_worker(const filesystem::path &worker_path, const filesystem::path &root_path)
        {
            if(!initialize_channel())
            {
                return false;
            }

            wstring command = ((get_quoted_argument(worker_path.wstring()) + L" ") + to_wstring(reinterpret_cast<uintptr_t>(pipe_write))) + L" ";
            command += get_quoted_argument(root_path.wstring());
            STARTUPINFOEXW startup{};
            startup.StartupInfo.cb = sizeof(startup);
            startup.lpAttributeList = attribute_list;
            DWORD flag = (EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED) | CREATE_NO_WINDOW;

            if(CreateProcessW(worker_path.c_str(), command.data(), nullptr, nullptr, TRUE, flag, nullptr, nullptr, &startup.StartupInfo, &process) == FALSE)
            {
                return false;
            }

            if(AssignProcessToJobObject(job, process.hProcess) == FALSE)
            {
                return false;
            }

            assigned = true;
            CloseHandle(pipe_write);
            pipe_write = nullptr;
            return ResumeThread(process.hThread) != static_cast<DWORD>(-1);
        }

        bool wait_worker(stop_token stop, chrono::steady_clock::time_point deadline)
        {
            while(!stop.stop_requested() && (chrono::steady_clock::now() < deadline))
            {
                DWORD result = WaitForSingleObject(process.hProcess, POLL_MILLISECONDS);

                if(result == WAIT_OBJECT_0)
                {
                    DWORD exit_code = 0u;
                    return ((GetExitCodeProcess(process.hProcess, &exit_code) != FALSE) && (exit_code == 0u)) && !stop.stop_requested();
                }

                if(result != WAIT_TIMEOUT)
                {
                    return false;
                }
            }

            return false;
        }

        bool read_reply(reply_t &reply)
        {
            DWORD available = 0u;

            if((PeekNamedPipe(pipe_read, nullptr, 0u, nullptr, &available, nullptr) == FALSE) || (available != static_cast<DWORD>(sizeof(reply))))
            {
                return false;
            }

            DWORD received = 0u;

            if((ReadFile(pipe_read, &reply, sizeof(reply), &received, nullptr) == FALSE) || (received != static_cast<DWORD>(sizeof(reply))))
            {
                return false;
            }

            return ((reply.signature == PACKET_SIGNATURE) && (reply.status <= query_status_t::failed)) && ((reply.free_byte_count <= reply.total_byte_count) && (find(reply.label.begin(), reply.label.end(), L'\0') != reply.label.end()));
        }

    public:
        implementation() = default;

        ~implementation()
        {
            if((process.hProcess != nullptr) && (WaitForSingleObject(process.hProcess, 0u) == WAIT_TIMEOUT))
            {
                if(assigned)
                {
                    TerminateJobObject(job, ERROR_CANCELLED);
                }
                else
                {
                    TerminateProcess(process.hProcess, ERROR_CANCELLED);
                }
            }

            if(attribute_list != nullptr)
            {
                DeleteProcThreadAttributeList(attribute_list);
            }

            for(HANDLE handle : {process.hThread, process.hProcess, pipe_write, pipe_read, job})
            {
                if(handle != nullptr)
                {
                    CloseHandle(handle);
                }
            }
        }

        void refresh_volume(drive_entry_t &drive, stop_token stop, const filesystem::path &worker_path)
        {
            drive.label.clear();
            drive.total_byte_count = 0u;
            drive.free_byte_count = 0u;
            drive.capacity_available = false;
            drive.volume_pending = false;
            drive.volume_query_completed = false;
            auto deadline = chrono::steady_clock::now() + QUERY_TIMEOUT;

            if((stop.stop_requested() || !start_worker(worker_path, drive.path)) || !wait_worker(stop, deadline))
            {
                return;
            }

            reply_t reply{};

            if(read_reply(reply))
            {
                drive.volume_query_completed = reply.status != query_status_t::failed;
                drive.label = reply.label.data();
                drive.total_byte_count = reply.total_byte_count;
                drive.free_byte_count = reply.free_byte_count;
                drive.capacity_available = reply.status == query_status_t::available;
            }
        }

        static int32_t run_worker(const wstring &root_path, uint64_t pipe_value)
        {
            if(pipe_value > static_cast<uint64_t>(numeric_limits<uintptr_t>::max()))
            {
                return 1;
            }

            HANDLE pipe = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(pipe_value));

            if((pipe == nullptr) || (GetFileType(pipe) != FILE_TYPE_PIPE))
            {
                return 1;
            }

            SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
            reply_t reply{};
            memset(&reply, 0, sizeof(reply));
            reply.signature = PACKET_SIGNATURE;
            reply.status = query_status_t::failed;
            GetVolumeInformationW(root_path.c_str(), reply.label.data(), static_cast<DWORD>(reply.label.size()), nullptr, nullptr, nullptr, nullptr, 0u);
            ULARGE_INTEGER available{};
            ULARGE_INTEGER total{};

            if(GetDiskFreeSpaceExW(root_path.c_str(), &available, &total, nullptr) != FALSE)
            {
                reply.total_byte_count = total.QuadPart;
                reply.free_byte_count = available.QuadPart;
                reply.status = query_status_t::available;
            }
            else
            {
                DWORD error = GetLastError();

                if(((error == ERROR_NOT_READY) || (error == ERROR_NO_MEDIA_IN_DRIVE)) || (error == ERROR_UNRECOGNIZED_VOLUME))
                {
                    reply.status = query_status_t::unavailable;
                }
            }

            DWORD written = 0u;
            bool sent = (WriteFile(pipe, &reply, sizeof(reply), &written, nullptr) != FALSE) && (written == static_cast<DWORD>(sizeof(reply)));
            CloseHandle(pipe);
            return sent ? 0 : 1;
        }
};

void volume_query::refresh_volume(drive_entry_t &drive, stop_token stop, const filesystem::path &worker_path)
{
    implementation worker;
    worker.refresh_volume(drive, stop, worker_path);
}

int32_t volume_query::run_worker(const wstring &root_path, uint64_t pipe_value)
{
    return implementation::run_worker(root_path, pipe_value);
}