#include "volume_query.h"
#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <vector>

using namespace std;

class volume_query::implementation
{
    private:
        using handle_ptr = unique_ptr<void, decltype([](HANDLE handle)
        {
            CloseHandle(handle);
        })>;

        struct worker_t
        {
            handle_ptr process;
            handle_ptr input;
            handle_ptr output;
            handle_ptr retiring;
            bool busy = false;
        };

        struct cache_entry_t
        {
            volume_reply_t reply;
            chrono::steady_clock::time_point expires;
        };

        static constexpr DWORD PIPE_CAPACITY = 4096u;
        static constexpr DWORD PIPE_WAIT_MILLISECOND = 1u;
        static constexpr chrono::seconds QUERY_TIMEOUT{2};
        static constexpr chrono::seconds CACHE_LIFETIME{10};
        filesystem::path worker_path;
        handle_ptr job;
        array<worker_t, WORKER_COUNT> worker_list;
        mutex gate;
        condition_variable_any ready;
        map<filesystem::path, cache_entry_t> cache;
        uint64_t cache_epoch = 0u;

        static bool create_channel(handle_ptr &reader, handle_ptr &writer)
        {
            SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
            HANDLE input = nullptr;
            HANDLE output = nullptr;

            if(!CreatePipe(&input, &output, &security, PIPE_CAPACITY))
            {
                return false;
            }

            reader.reset(input);
            writer.reset(output);
            return true;
        }

        static void close_worker(worker_t &worker)
        {
            if(worker.process && (WaitForSingleObject(worker.process.get(), 0u) == WAIT_TIMEOUT))
            {
                if(!TerminateProcess(worker.process.get(), ERROR_CANCELLED))
                {
                    // Closing the pipe gives a responsive helper another way to exit.
                    worker.input.reset();
                }

                worker.retiring = move(worker.process);
            }

            worker.input.reset();
            worker.output.reset();
            worker.process.reset();
        }

        bool start_worker(worker_t &worker, stop_token stop = {})
        {
            if(stop.stop_requested())
            {
                return false;
            }

            if(worker.retiring)
            {
                if(WaitForSingleObject(worker.retiring.get(), 0u) != WAIT_OBJECT_0)
                {
                    return false;
                }

                worker.retiring.reset();
            }

            handle_ptr input;
            handle_ptr output;
            handle_ptr child_input;
            handle_ptr child_output;

            if((!job || !create_channel(child_input, input)) || !create_channel(output, child_output))
            {
                return false;
            }

            if(!SetHandleInformation(input.get(), HANDLE_FLAG_INHERIT, 0u) || !SetHandleInformation(output.get(), HANDLE_FLAG_INHERIT, 0u))
            {
                return false;
            }

            SIZE_T size = 0u;
            InitializeProcThreadAttributeList(nullptr, 2u, 0u, &size);
            vector<uint8_t> attribute_buffer(size);
            auto attribute_list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_buffer.data());

            if(!InitializeProcThreadAttributeList(attribute_list, 2u, 0u, &size))
            {
                return false;
            }

            unique_ptr<remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, decltype(&DeleteProcThreadAttributeList)> attributes(attribute_list, DeleteProcThreadAttributeList);
            HANDLE child_handle_list[]{child_input.get(), child_output.get()};
            HANDLE child_job_list[]{job.get()};

            if(!UpdateProcThreadAttribute(attributes.get(), 0u, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, child_handle_list, sizeof(child_handle_list), nullptr, nullptr) || !UpdateProcThreadAttribute(attributes.get(), 0u, PROC_THREAD_ATTRIBUTE_JOB_LIST, child_job_list, sizeof(child_job_list), nullptr, nullptr))
            {
                return false;
            }

            STARTUPINFOEXW startup{};
            startup.StartupInfo.cb = sizeof(startup);
            startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
            startup.StartupInfo.hStdInput = child_input.get();
            startup.StartupInfo.hStdOutput = child_output.get();
            startup.StartupInfo.hStdError = child_output.get();
            startup.lpAttributeList = attributes.get();
            wstring command = (L"\"" + worker_path.wstring()) + L"\" --worker";
            PROCESS_INFORMATION process{};
            DWORD flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW;

            if(!CreateProcessW(worker_path.c_str(), command.data(), nullptr, nullptr, TRUE, flags, nullptr, nullptr, &startup.StartupInfo, &process))
            {
                return false;
            }

            handle_ptr thread(process.hThread);
            worker.process.reset(process.hProcess);
            worker.input = move(input);
            worker.output = move(output);
            child_input.reset();
            child_output.reset();
            uint32_t signature = 0u;

            if(receive_packet(worker, &signature, sizeof(signature), stop) && (signature == volume_reply_t::READY_SIGNATURE))
            {
                return true;
            }

            close_worker(worker);
            return false;
        }

        static bool write_packet(HANDLE pipe, const void *packet, DWORD size)
        {
            DWORD transferred = 0u;
            return (WriteFile(pipe, packet, size, &transferred, nullptr) != FALSE) && (transferred == size);
        }

        static bool read_packet(HANDLE pipe, void *packet, DWORD size)
        {
            auto next = static_cast<uint8_t *>(packet);

            while(size != 0u)
            {
                DWORD received = 0u;

                if(!ReadFile(pipe, next, size, &received, nullptr) || (received == 0u))
                {
                    return false;
                }

                next += received;
                size -= received;
            }

            return true;
        }

        static bool receive_packet(worker_t &worker, void *packet, DWORD size, stop_token stop)
        {
            auto deadline = chrono::steady_clock::now() + QUERY_TIMEOUT;

            while(!stop.stop_requested() && (chrono::steady_clock::now() < deadline))
            {
                DWORD available = 0u;

                if(!PeekNamedPipe(worker.output.get(), nullptr, 0u, nullptr, &available, nullptr) || (available > size))
                {
                    return false;
                }

                if(available == size)
                {
                    return read_packet(worker.output.get(), packet, size);
                }

                if(WaitForSingleObject(worker.process.get(), PIPE_WAIT_MILLISECOND) != WAIT_TIMEOUT)
                {
                    return false;
                }
            }

            return false;
        }

        static bool receive_reply(worker_t &worker, volume_reply_t &reply, stop_token stop)
        {
            return receive_packet(worker, &reply, sizeof(reply), stop) && (((reply.signature == volume_reply_t::SIGNATURE) && (reply.status <= volume_reply_t::status_t::failed)) && ((reply.free_byte_count <= reply.total_byte_count) && (find(reply.label.begin(), reply.label.end(), L'\0') != reply.label.end())));
        }

        static void apply_reply(drive_entry_t &drive, const volume_reply_t &reply)
        {
            drive.label = reply.label.data();
            drive.total_byte_count = reply.total_byte_count;
            drive.free_byte_count = reply.free_byte_count;
            drive.capacity_available = reply.status == volume_reply_t::status_t::available;
            drive.volume_query_completed = reply.status != volume_reply_t::status_t::failed;
        }

        void release_worker(worker_t &worker)
        {
            {
                lock_guard lock(gate);
                worker.busy = false;
            }

            ready.notify_one();
        }

    public:
        explicit implementation(const filesystem::path &path) : worker_path(path), job(CreateJobObjectW(nullptr, nullptr))
        {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
            limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

            if(!job || !SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limit, sizeof(limit)))
            {
                job.reset();
            }
        }

        void prepare_worker(stop_token stop)
        {
            worker_t *worker = nullptr;
            {
                lock_guard lock(gate);

                auto found = ranges::find_if(worker_list, [](const worker_t &value)
                {
                    return !value.busy && !value.process;
                });

                if(found == worker_list.end())
                {
                    return;
                }

                found->busy = true;
                worker = &(*found);
            }

            try
            {
                start_worker(*worker, stop);
            }
            catch(...)
            {
                close_worker(*worker);
            }

            release_worker(*worker);
        }

        void invalidate_cache()
        {
            lock_guard lock(gate);
            cache.clear();
            cache_epoch++;
        }

        void refresh_volume(drive_entry_t &drive, stop_token stop)
        {
            apply_reply(drive, {});
            drive.volume_pending = false;
            volume_request_t request;
            auto path = drive.path.lexically_normal();
            const auto &root = path.native();

            if((root.empty() || (root.size() >= request.root.size())) || stop.stop_requested())
            {
                return;
            }

            copy(root.begin(), root.end(), request.root.begin());
            worker_t *worker = nullptr;
            uint64_t epoch = 0u;
            {
                unique_lock lock(gate);

                if(auto found = cache.find(path); (found != cache.end()) && (found->second.expires > chrono::steady_clock::now()))
                {
                    apply_reply(drive, found->second.reply);
                    return;
                }

                if(!ready.wait(lock, stop, [this]()
                {
                    return ranges::any_of(worker_list, [](const worker_t &value)
                    {
                        return !value.busy;
                    });
                }) ||

                stop.stop_requested())
                {
                    return;
                }

                auto found = ranges::find_if(worker_list, [](const worker_t &value)
                {
                    return !value.busy && static_cast<bool>(value.process);
                });

                if(found == worker_list.end())
                {
                    found = ranges::find_if(worker_list, [](const worker_t &value)
                    {
                        return !value.busy && (!value.retiring || (WaitForSingleObject(value.retiring.get(), 0u) == WAIT_OBJECT_0));
                    });

                    if(found == worker_list.end())
                    {
                        return;
                    }
                }

                found->busy = true;
                worker = &(*found);
                epoch = cache_epoch;
            }

            try
            {
                volume_reply_t reply;
                bool started = worker->process || start_worker(*worker, stop);

                if((started && write_packet(worker->input.get(), &request, sizeof(request))) && receive_reply(*worker, reply, stop))
                {
                    lock_guard lock(gate);

                    if((epoch == cache_epoch) && !stop.stop_requested())
                    {
                        apply_reply(drive, reply);

                        if(drive.volume_query_completed)
                        {
                            cache.insert_or_assign(path, cache_entry_t{reply, chrono::steady_clock::now() + CACHE_LIFETIME});
                        }
                    }
                }
                else
                {
                    close_worker(*worker);

                    if(started)
                    {
                        start_worker(*worker, stop);
                    }
                }
            }
            catch(...)
            {
                close_worker(*worker);
                release_worker(*worker);
                throw;
            }

            release_worker(*worker);
        }

        static int32_t run_worker()
        {
            HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
            HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);

            if((GetFileType(input) != FILE_TYPE_PIPE) || (GetFileType(output) != FILE_TYPE_PIPE))
            {
                return 1;
            }

            SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
            constexpr uint32_t SIGNATURE = volume_reply_t::READY_SIGNATURE;

            if(!write_packet(output, &SIGNATURE, sizeof(SIGNATURE)))
            {
                return 1;
            }

            volume_request_t request;

            while(read_packet(input, &request, sizeof(request)))
            {
                volume_reply_t reply;

                if((request.root.front() != L'\0') && (find(request.root.begin(), request.root.end(), L'\0') != request.root.end()))
                {
                    GetVolumeInformationW(request.root.data(), reply.label.data(), static_cast<DWORD>(reply.label.size()), nullptr, nullptr, nullptr, nullptr, 0u);
                    ULARGE_INTEGER available{};
                    ULARGE_INTEGER total{};

                    if(GetDiskFreeSpaceExW(request.root.data(), &available, &total, nullptr))
                    {
                        reply.total_byte_count = total.QuadPart;
                        reply.free_byte_count = available.QuadPart;
                        reply.status = volume_reply_t::status_t::available;
                    }
                    else
                    {
                        DWORD error = GetLastError();

                        if(((error == ERROR_NOT_READY) || (error == ERROR_NO_MEDIA_IN_DRIVE)) || (error == ERROR_UNRECOGNIZED_VOLUME))
                        {
                            reply.status = volume_reply_t::status_t::unavailable;
                        }
                    }
                }

                if(!write_packet(output, &reply, sizeof(reply)))
                {
                    return 1;
                }
            }

            return 0;
        }
};

volume_query::volume_query(const filesystem::path &worker_path) : state(make_unique<implementation>(worker_path))
{
}

volume_query::~volume_query() = default;

void volume_query::prepare_worker(stop_token stop)
{
    state->prepare_worker(stop);
}

void volume_query::invalidate_cache()
{
    state->invalidate_cache();
}

void volume_query::refresh_volume(drive_entry_t &drive, stop_token stop)
{
    state->refresh_volume(drive, stop);
}

int32_t volume_query::run_worker()
{
    return implementation::run_worker();
}