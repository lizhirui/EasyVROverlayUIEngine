#include "process_metric.h"
#include <Windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <limits>
#include <memory>
#include <unordered_map>
#include <utility>

using namespace std;

class process_metric::implementation
{
    private:
        struct cpu_sample_t
        {
            uint64_t created = 0u;
            uint64_t total = 0u;
            chrono::steady_clock::time_point time;
            chrono::steady_clock::time_point last_access;
            chrono::steady_clock::time_point first_seen;
            shared_ptr<void> handle;
            process_metric_t metric;
        };

        static constexpr chrono::milliseconds SAMPLE_INTERVAL{500};
        static constexpr chrono::seconds CACHE_RETENTION{30};
        static constexpr uint64_t FILETIME_TICK_PER_SECOND = 10000000u;
        static constexpr wchar_t GPU_COUNTER_PATH[] = L"\\GPU Engine(*)\\Utilization Percentage";
        static constexpr wchar_t PID_PREFIX[] = L"pid_";
        chrono::steady_clock::time_point last_refresh = chrono::steady_clock::now();
        PDH_HQUERY query = nullptr;
        PDH_HCOUNTER counter = nullptr;
        unordered_map<uint32_t, cpu_sample_t> cpu_sample_map;
        unordered_map<uint32_t, double> gpu_percent_map;

        static bool is_process_alive(const shared_ptr<void> &handle)
        {
            DWORD exit_code = 0u;
            return (GetExitCodeProcess(handle.get(), &exit_code) != FALSE) && (exit_code == STILL_ACTIVE);
        }

        process_metric_t get_cached_metric(uint32_t process_id, const cpu_sample_t &sample) const
        {
            process_metric_t result = sample.metric;
            auto gpu = gpu_percent_map.find(process_id);

            if((last_refresh > sample.first_seen) && (gpu != gpu_percent_map.end()))
            {
                result.gpu_percent = gpu->second;
            }

            return result;
        }

        static uint64_t get_filetime_value(const FILETIME &value)
        {
            return (static_cast<uint64_t>(value.dwHighDateTime) << 32u) | static_cast<uint64_t>(value.dwLowDateTime);
        }

        static uint32_t get_instance_process_id(const wchar_t *name)
        {
            const wchar_t *start = wcsstr(name, PID_PREFIX);

            if(start == nullptr)
            {
                return 0u;
            }

            start += (sizeof(PID_PREFIX) / sizeof(wchar_t)) - 1u;
            wchar_t *end = nullptr;
            errno = 0;
            auto value = wcstoull(start, &end, 10);

            if(((end == start) || ((*end != L'_') && (*end != L'\0'))) || ((errno == ERANGE) || (value > static_cast<decltype(value)>(numeric_limits<uint32_t>::max()))))
            {
                return 0u;
            }

            return static_cast<uint32_t>(value);
        }

    public:
        implementation()
        {
            if(PdhOpenQueryW(nullptr, 0u, &query) != ERROR_SUCCESS)
            {
                query = nullptr;
                return;
            }

            if(PdhAddEnglishCounterW(query, GPU_COUNTER_PATH, 0u, &counter) != ERROR_SUCCESS)
            {
                PdhCloseQuery(query);
                query = nullptr;
                counter = nullptr;
                return;
            }

            PdhCollectQueryData(query);
            last_refresh = chrono::steady_clock::now();
        }

        ~implementation()
        {
            if(query != nullptr)
            {
                PdhCloseQuery(query);
            }
        }

        void refresh()
        {
            auto now = chrono::steady_clock::now();

            if((now - last_refresh) < SAMPLE_INTERVAL)
            {
                return;
            }

            last_refresh = now;

            erase_if(cpu_sample_map, [now](const auto &entry)
            {
                return ((now - entry.second.last_access) >= CACHE_RETENTION) || !is_process_alive(entry.second.handle);
            });

            gpu_percent_map.clear();

            if((query == nullptr) || (PdhCollectQueryData(query) != ERROR_SUCCESS))
            {
                return;
            }

            DWORD byte_count = 0u;
            DWORD item_count = 0u;
            PDH_STATUS status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &byte_count, &item_count, nullptr);

            if((status != PDH_MORE_DATA) || (byte_count == 0u))
            {
                return;
            }

            auto buffer = make_unique<uint8_t[]>(static_cast<size_t>(byte_count));
            auto *item_list = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(buffer.get());
            status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &byte_count, &item_count, item_list);

            if(status != ERROR_SUCCESS)
            {
                return;
            }

            for(DWORD index = 0u;index < item_count;index++)
            {
                const auto &item = item_list[index];

                if(((item.FmtValue.CStatus != PDH_CSTATUS_VALID_DATA) && (item.FmtValue.CStatus != PDH_CSTATUS_NEW_DATA)) || !isfinite(item.FmtValue.doubleValue))
                {
                    continue;
                }

                uint32_t process_id = get_instance_process_id(item.szName);

                if(process_id != 0u)
                {
                    gpu_percent_map[process_id] = min(100.0, gpu_percent_map[process_id] + clamp(item.FmtValue.doubleValue, 0.0, 100.0));
                }
            }
        }

        process_metric_t get_metric(const process_identity_t &process)
        {
            auto now = chrono::steady_clock::now();
            auto previous = cpu_sample_map.find(process.id);
            bool cached = ((previous != cpu_sample_map.end()) && (previous->second.created == process.created)) && is_process_alive(previous->second.handle);

            if(cached)
            {
                previous->second.last_access = now;

                if((now - previous->second.time) < SAMPLE_INTERVAL)
                {
                    return get_cached_metric(process.id, previous->second);
                }
            }

            shared_ptr<void> handle = cached ? previous->second.handle : shared_ptr<void>(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process.id), [](void *value)
            {
                if(value != nullptr)
                {
                    CloseHandle(value);
                }
            });

            auto invalidate_sample = [&]()
            {
                if((previous != cpu_sample_map.end()) && (previous->second.created == process.created))
                {
                    cpu_sample_map.erase(previous);
                }
            };

            if(!handle)
            {
                invalidate_sample();
                return {};
            }

            FILETIME created{};
            FILETIME exited{};
            FILETIME kernel{};
            FILETIME user{};
            BOOL valid = GetProcessTimes(handle.get(), &created, &exited, &kernel, &user);

            if(((valid == FALSE) || (get_filetime_value(created) != process.created)) || (get_filetime_value(exited) != 0u))
            {
                invalidate_sample();
                return {};
            }

            process_metric_t result;
            PROCESS_MEMORY_COUNTERS memory{};
            memory.cb = static_cast<DWORD>(sizeof(memory));

            if(GetProcessMemoryInfo(handle.get(), &memory, memory.cb) != FALSE)
            {
                result.memory_bytes = static_cast<uint64_t>(memory.WorkingSetSize);
            }

            now = chrono::steady_clock::now();
            uint64_t total = get_filetime_value(kernel) + get_filetime_value(user);

            if(cached && (total >= previous->second.total))
            {
                double elapsed = chrono::duration<double>(now - previous->second.time).count();
                uint32_t core_count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);

                if((elapsed > 0.0) && (core_count > 0u))
                {
                    double cpu_seconds = static_cast<double>(total - previous->second.total) / static_cast<double>(FILETIME_TICK_PER_SECOND);
                    result.cpu_percent = clamp((cpu_seconds / (elapsed * static_cast<double>(core_count))) * 100.0, 0.0, 100.0);
                }
            }

            auto first_seen = cached ? previous->second.first_seen : now;
            auto sample = cpu_sample_t{process.created, total, now, now, first_seen, move(handle), result};
            auto stored = cpu_sample_map.insert_or_assign(process.id, move(sample)).first;
            return get_cached_metric(process.id, stored->second);
        }

        bool terminate(const process_identity_t &process) const
        {
            HANDLE handle = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process.id);

            if(handle == nullptr)
            {
                return false;
            }

            FILETIME created{};
            FILETIME exited{};
            FILETIME kernel{};
            FILETIME user{};
            bool valid = (GetProcessTimes(handle, &created, &exited, &kernel, &user) != FALSE) && (get_filetime_value(created) == process.created);
            bool stopped = valid && (TerminateProcess(handle, 1u) != FALSE);
            CloseHandle(handle);
            return stopped;
        }
};

process_metric::process_metric() : state(make_unique<implementation>())
{
}

process_metric::~process_metric() = default;

void process_metric::refresh()
{
    state->refresh();
}

process_metric_t process_metric::get_metric(const process_identity_t &process)
{
    return state->get_metric(process);
}

bool process_metric::terminate(const process_identity_t &process) const
{
    return state->terminate(process);
}