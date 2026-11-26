#include "gpu_usage.h"
#include <Windows.h>
#include <ShlObj.h>
#include <dxgi1_4.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <format>
#include <map>
#include <mutex>
#include <thread>
#include <tuple>
#include <utility>

using namespace std;
using Microsoft::WRL::ComPtr;

class gpu_usage::implementation
{
    private:
        using handle_ptr = unique_ptr<void, decltype([](HANDLE handle)
        {
            CloseHandle(handle);
        })>;

        struct counter_t
        {
            gpu_counter_type_t counter_type;
            const wchar_t *path;
            PDH_HCOUNTER handle = nullptr;
        };

        struct nvml_process_t
        {
            uint32_t pid;
            uint64_t memory;
            uint32_t gpu_instance;
            uint32_t compute_instance;
        };

        class sampler
        {
            private:
                using nvml_device = void *;
                using nvml_init = int32_t (*)();
                using nvml_count = int32_t (*)(uint32_t *);
                using nvml_index = int32_t (*)(uint32_t, nvml_device *);
                using nvml_pci = int32_t (*)(const char *, nvml_device *);
                using nvml_query = int32_t (*)(nvml_device, uint32_t *, nvml_process_t *);
                using cuda_count = int32_t (*)(int32_t *);
                using cuda_index = int32_t (*)(int32_t *, int32_t);
                using cuda_luid = int32_t (*)(char *, uint32_t *, int32_t);
                using cuda_pci = int32_t (*)(char *, int32_t, int32_t);
                static constexpr int32_t NVML_SUCCESS_CODE = 0;
                static constexpr int32_t NVML_INSUFFICIENT_SIZE_CODE = 7;
                static constexpr uint32_t NVIDIA_VENDOR_ID = 0x10deu;
                static constexpr size_t MAXIMUM_BUFFER_BYTES = (32u * 1024u) * 1024u;
                static constexpr uint32_t MAXIMUM_PROCESS_COUNT = 65536u;
                PDH_HQUERY query = nullptr;
                array<counter_t, 5u> counter_list{{{gpu_counter_type_t::dedicated, L"\\GPU Process Memory(*)\\Dedicated Usage"}, {gpu_counter_type_t::shared, L"\\GPU Process Memory(*)\\Shared Usage"}, {gpu_counter_type_t::engine, L"\\GPU Engine(*)\\Utilization Percentage"}, {gpu_counter_type_t::adapter_dedicated, L"\\GPU Adapter Memory(*)\\Dedicated Usage"}, {gpu_counter_type_t::adapter_shared, L"\\GPU Adapter Memory(*)\\Shared Usage"}}};
                HMODULE nvml = nullptr;
                HMODULE cuda = nullptr;
                nvml_init shutdown = nullptr;
                nvml_count get_count = nullptr;
                nvml_index get_by_index = nullptr;
                nvml_pci get_by_pci = nullptr;
                nvml_query get_graphics = nullptr;
                nvml_query get_compute = nullptr;
                map<uint64_t, nvml_device> device_map;

                template <typename function_type>
                function_type get_nvml_function(const char *name) const
                {
                    return bit_cast<function_type>(GetProcAddress(nvml, name));
                }

                void collect_counter(vector<gpu_adapter_t> &adapter_list, const counter_t &counter) const
                {
                    if(!counter.handle)
                    {
                        return;
                    }

                    bool engine = counter.counter_type == gpu_counter_type_t::engine;
                    DWORD format = engine ? (PDH_FMT_DOUBLE | PDH_FMT_NOCAP100) : PDH_FMT_LARGE;
                    DWORD bytes = 0u;
                    DWORD count = 0u;
                    auto status = PdhGetFormattedCounterArrayW(counter.handle, format, &bytes, &count, nullptr);
                    bool process_counter = (counter.counter_type != gpu_counter_type_t::adapter_dedicated) && (counter.counter_type != gpu_counter_type_t::adapter_shared);

                    if(((status == ERROR_SUCCESS) && (count == 0u)) && process_counter)
                    {
                        for(auto &adapter : adapter_list)
                        {
                            adapter.process_data_available = true;
                        }
                    }

                    if((status != PDH_MORE_DATA) || (bytes > MAXIMUM_BUFFER_BYTES))
                    {
                        return;
                    }

                    vector<PDH_FMT_COUNTERVALUE_ITEM_W> buffer(((static_cast<size_t>(bytes) + sizeof(PDH_FMT_COUNTERVALUE_ITEM_W)) - 1u) / sizeof(PDH_FMT_COUNTERVALUE_ITEM_W));

                    if(PdhGetFormattedCounterArrayW(counter.handle, format, &bytes, &count, buffer.data()) != ERROR_SUCCESS)
                    {
                        return;
                    }

                    for(DWORD index = 0u;index < count;index++)
                    {
                        const auto &item = buffer[index];
                        auto item_status = item.FmtValue.CStatus;

                        if(item.szName && ((item_status == PDH_CSTATUS_VALID_DATA) || (item_status == PDH_CSTATUS_NEW_DATA)))
                        {
                            uint64_t memory = engine ? 0u : static_cast<uint64_t>(max(0ll, item.FmtValue.largeValue));
                            merge_counter(adapter_list, counter.counter_type, item.szName, memory, engine ? item.FmtValue.doubleValue : 0.0);
                        }
                    }
                }

                void collect_device_identity()
                {
                    if(!get_by_pci)
                    {
                        return;
                    }

                    cuda = LoadLibraryExW(L"nvcuda.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);

                    if(!cuda)
                    {
                        return;
                    }

                    auto initialize = bit_cast<int32_t (*)(uint32_t)>(GetProcAddress(cuda, "cuInit"));
                    auto get_device_count = bit_cast<cuda_count>(GetProcAddress(cuda, "cuDeviceGetCount"));
                    auto get_device = bit_cast<cuda_index>(GetProcAddress(cuda, "cuDeviceGet"));
                    auto get_luid = bit_cast<cuda_luid>(GetProcAddress(cuda, "cuDeviceGetLuid"));
                    auto get_pci = bit_cast<cuda_pci>(GetProcAddress(cuda, "cuDeviceGetPCIBusId"));
                    int32_t count = 0;

                    if((((((!initialize || !get_device_count) || !get_device) || !get_luid) || !get_pci) || (initialize(0u) != 0)) || (get_device_count(&count) != 0))
                    {
                        return;
                    }

                    for(int32_t index = 0;index < count;index++)
                    {
                        int32_t ordinal = 0;
                        array<char, sizeof(uint64_t)> luid{};
                        uint32_t node_mask = 0u;
                        array<char, 32u> pci{};
                        nvml_device device = nullptr;

                        if((((get_device(&ordinal, index) == 0) && (get_luid(luid.data(), &node_mask, ordinal) == 0)) && (get_pci(pci.data(), static_cast<int32_t>(pci.size()), ordinal) == 0)) && (get_by_pci(pci.data(), &device) == NVML_SUCCESS_CODE))
                        {
                            auto [entry, inserted] = device_map.try_emplace(bit_cast<uint64_t>(luid), device);

                            if(!inserted && (entry->second != device))
                            {
                                entry->second = nullptr;
                            }
                        }
                    }
                }

                nvml_device get_nvml_device(uint64_t luid, size_t nvidia_count) const
                {
                    if(auto found = device_map.find(luid); found != device_map.end())
                    {
                        return found->second;
                    }

                    nvml_device device = nullptr;
                    uint32_t count = 0u;

                    if((((nvidia_count == 1u) && get_count) && get_by_index) && ((get_count(&count) == NVML_SUCCESS_CODE) && (count == 1u)))
                    {
                        if(get_by_index(0u, &device) == NVML_SUCCESS_CODE)
                        {
                            return device;
                        }
                    }

                    return nullptr;
                }

                static bool collect_nvml_process(gpu_adapter_t &adapter, nvml_device device, nvml_query get_process, bool graphics)
                {
                    if(!get_process || !device)
                    {
                        return false;
                    }

                    uint32_t count = 0u;
                    auto status = get_process(device, &count, nullptr);

                    if(status == NVML_SUCCESS_CODE)
                    {
                        return true;
                    }

                    for(size_t attempt = 0u;((attempt < 3u) && (status == NVML_INSUFFICIENT_SIZE_CODE)) && (count <= MAXIMUM_PROCESS_COUNT);attempt++)
                    {
                        vector<nvml_process_t> process_list(static_cast<size_t>(count) + 16u);
                        count = static_cast<uint32_t>(process_list.size());
                        status = get_process(device, &count, process_list.data());

                        if(status == NVML_SUCCESS_CODE)
                        {
                            process_list.resize(count);

                            for(const auto &item : process_list)
                            {
                                if(item.pid != 0u)
                                {
                                    auto &process = get_process_entry(adapter, item.pid);

                                    if(graphics)
                                    {
                                        process.graphics = true;
                                    }
                                    else
                                    {
                                        process.compute = true;
                                    }
                                }
                            }

                            return true;
                        }
                    }

                    return false;
                }

                void collect_nvml(vector<gpu_adapter_t> &adapter_list) const
                {
                    if(!nvml)
                    {
                        return;
                    }

                    auto count = static_cast<size_t>(ranges::count(adapter_list, true, &gpu_adapter_t::nvidia));

                    for(auto &adapter : adapter_list)
                    {
                        if(adapter.nvidia)
                        {
                            auto device = get_nvml_device(adapter.luid, count);
                            adapter.graphics_available = collect_nvml_process(adapter, device, get_graphics, true);
                            adapter.compute_available = collect_nvml_process(adapter, device, get_compute, false);
                        }
                    }
                }

                static void read_process_identity(vector<gpu_adapter_t> &adapter_list, uint64_t sampled_at)
                {
                    static constexpr DWORD IMAGE_PATH_CAPACITY = 32768u;
                    map<uint32_t, pair<wstring, uint64_t>> identity_map;
                    wstring image_path(IMAGE_PATH_CAPACITY, L'\0');

                    for(auto &adapter : adapter_list)
                    {
                        for(auto &process : adapter.process_list)
                        {
                            auto [entry, inserted] = identity_map.try_emplace(process.pid);

                            if(inserted)
                            {
                                handle_ptr handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process.pid));
                                uint64_t creation_time = get_creation_time(handle.get());
                                DWORD capacity = IMAGE_PATH_CAPACITY;

                                if(((creation_time != 0u) && (creation_time < sampled_at)) && QueryFullProcessImageNameW(handle.get(), 0u, image_path.data(), &capacity))
                                {
                                    entry->second.first = filesystem::path(wstring_view(image_path.data(), capacity)).filename().native();
                                    entry->second.second = (process.pid == GetCurrentProcessId()) ? 0u : creation_time;
                                }
                            }

                            process.name = entry->second.first;
                            process.creation_time = entry->second.second;
                        }
                    }
                }

                static gpu_snapshot_t get_adapter_snapshot()
                {
                    gpu_snapshot_t result;
                    ComPtr<IDXGIFactory1> factory;

                    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
                    {
                        result.failed = true;
                        return result;
                    }

                    for(UINT index = 0u;;index++)
                    {
                        ComPtr<IDXGIAdapter1> adapter;

                        if(FAILED(factory->EnumAdapters1(index, (&adapter))))
                        {
                            break;
                        }

                        DXGI_ADAPTER_DESC1 description{};

                        if(FAILED(adapter->GetDesc1(&description)) || ((description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0u))
                        {
                            continue;
                        }

                        gpu_adapter_t item;
                        item.name = description.Description;
                        item.luid = bit_cast<uint64_t>(description.AdapterLuid);
                        item.nvidia = description.VendorId == NVIDIA_VENDOR_ID;
                        item.dedicated_capacity = description.DedicatedVideoMemory + description.DedicatedSystemMemory;
                        item.shared_capacity = description.SharedSystemMemory;
                        ComPtr<IDXGIAdapter3> memory_query;

                        if(SUCCEEDED(adapter.As(&memory_query)))
                        {
                            DXGI_QUERY_VIDEO_MEMORY_INFO memory{};

                            if(SUCCEEDED(memory_query->QueryVideoMemoryInfo(0u, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &memory)))
                            {
                                item.dedicated_budget = memory.Budget;
                                item.local_process_usage = memory.CurrentUsage;
                            }

                            if(SUCCEEDED(memory_query->QueryVideoMemoryInfo(0u, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &memory)))
                            {
                                item.shared_budget = memory.Budget;
                                item.non_local_process_usage = memory.CurrentUsage;
                            }
                        }

                        result.adapter_list.push_back(move(item));
                    }

                    return result;
                }

            public:
                sampler()
                {
                    if(PdhOpenQueryW(nullptr, 0u, &query) == ERROR_SUCCESS)
                    {
                        for(auto &counter : counter_list)
                        {
                            PdhAddEnglishCounterW(query, counter.path, 0u, &counter.handle);
                        }
                    }

                    nvml = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);

                    if(!nvml)
                    {
                        wchar_t directory[MAX_PATH]{};

                        if(SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, SHGFP_TYPE_CURRENT, directory)))
                        {
                            auto library = filesystem::path(directory) / L"NVIDIA Corporation/NVSMI/nvml.dll";
                            nvml = LoadLibraryExW(library.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
                        }
                    }

                    if(nvml)
                    {
                        auto initialize = get_nvml_function<nvml_init>("nvmlInit_v2");

                        if(initialize && (initialize() == NVML_SUCCESS_CODE))
                        {
                            shutdown = get_nvml_function<nvml_init>("nvmlShutdown");
                            get_by_pci = get_nvml_function<nvml_pci>("nvmlDeviceGetHandleByPciBusId_v2");
                            get_by_index = get_nvml_function<nvml_index>("nvmlDeviceGetHandleByIndex_v2");
                            get_count = get_nvml_function<nvml_count>("nvmlDeviceGetCount_v2");
                            get_graphics = get_nvml_function<nvml_query>("nvmlDeviceGetGraphicsRunningProcesses_v3");
                            get_compute = get_nvml_function<nvml_query>("nvmlDeviceGetComputeRunningProcesses_v3");
                            collect_device_identity();
                        }
                    }
                }

                ~sampler()
                {
                    if(cuda)
                    {
                        FreeLibrary(cuda);
                    }

                    if(shutdown)
                    {
                        shutdown();
                    }

                    if(nvml)
                    {
                        FreeLibrary(nvml);
                    }

                    if(query)
                    {
                        PdhCloseQuery(query);
                    }
                }

                gpu_snapshot_t collect_snapshot() const
                {
                    auto result = get_adapter_snapshot();
                    FILETIME sample_time{};
                    GetSystemTimePreciseAsFileTime(&sample_time);

                    if(query && (PdhCollectQueryData(query) == ERROR_SUCCESS))
                    {
                        for(const auto &counter : counter_list)
                        {
                            collect_counter(result.adapter_list, counter);
                        }
                    }

                    collect_nvml(result.adapter_list);

                    for(auto &adapter : result.adapter_list)
                    {
                        erase_if(adapter.process_list, [](const gpu_process_t &item)
                        {
                            return ((((!item.graphics && !item.compute) && (item.dedicated == 0u)) && (item.shared == 0u)) && (item.utilization_3d == 0.0)) && (item.utilization_copy == 0.0);
                        });
                    }

                    read_process_identity(result.adapter_list, bit_cast<uint64_t>(sample_time));
                    return result;
                }
        };

        static constexpr chrono::milliseconds INTERVAL{1500};
        mutex gate;
        condition_variable wake;
        optional<gpu_snapshot_t> snapshot;
        uint64_t revision = 0u;
        bool active = false;
        bool refresh = false;
        bool stopped = false;
        bool started = false;

        static uint64_t get_creation_time(HANDLE process)
        {
            FILETIME creation{};
            FILETIME exit{};
            FILETIME kernel{};
            FILETIME user{};
            return (process && GetProcessTimes(process, &creation, &exit, &kernel, &user)) ? bit_cast<uint64_t>(creation) : 0u;
        }

        static bool read_number(wstring_view &text, uint32_t &value, uint32_t base = 10u)
        {
            value = 0u;
            size_t count = 0u;

            if((base == 16u) && !text.starts_with(L"0x"))
            {
                return false;
            }

            if(base == 16u)
            {
                text.remove_prefix(2u);
            }

            for(wchar_t character : text)
            {
                uint32_t digit = base;

                if((character >= L'0') && (character <= L'9'))
                {
                    digit = static_cast<uint32_t>(character - L'0');
                }
                else if((character >= L'a') && (character <= L'f'))
                {
                    digit = static_cast<uint32_t>(character - L'a') + 10u;
                }
                else if((character >= L'A') && (character <= L'F'))
                {
                    digit = static_cast<uint32_t>(character - L'A') + 10u;
                }

                if(digit >= base)
                {
                    break;
                }

                if(value > ((UINT32_MAX - digit) / base))
                {
                    return false;
                }

                value = (value * base) + digit;
                count++;
            }

            text.remove_prefix(count);
            return count > 0u;
        }

        static bool consume_prefix(wstring_view &value, wstring_view prefix)
        {
            if(!value.starts_with(prefix))
            {
                return false;
            }

            value.remove_prefix(prefix.size());
            return true;
        }

        static uint64_t combine_identifier(uint32_t high, uint32_t low)
        {
            return (static_cast<uint64_t>(high) << 32u) | static_cast<uint64_t>(low);
        }

        static gpu_process_t &get_process_entry(gpu_adapter_t &adapter, uint32_t pid)
        {
            auto found = ranges::find(adapter.process_list, pid, &gpu_process_t::pid);

            if(found != adapter.process_list.end())
            {
                return *found;
            }

            auto &item = adapter.process_list.emplace_back();
            item.pid = pid;
            return item;
        }

        static void add_usage(gpu_process_t &target, const gpu_process_t &value)
        {
            bool first = target.pid_count == 0u;
            target.dedicated_available = (first || target.dedicated_available) && value.dedicated_available;
            target.shared_available = (first || target.shared_available) && value.shared_available;
            target.utilization_3d_available = (first || target.utilization_3d_available) && value.utilization_3d_available;
            target.utilization_copy_available = (first || target.utilization_copy_available) && value.utilization_copy_available;
            target.dedicated += value.dedicated;
            target.shared += value.shared;
            target.utilization_3d += value.utilization_3d;
            target.utilization_copy += value.utilization_copy;
            target.copy_channel_set.insert(value.copy_channel_set.begin(), value.copy_channel_set.end());
        }

        void run_sampler()
        {
            unique_ptr<sampler> collector;
            uint64_t sampled_revision = 0u;
            auto deadline = chrono::steady_clock::time_point{};
            unique_lock lock(gate);

            while(!stopped)
            {
                if(!active)
                {
                    wake.wait(lock, [this]()
                    {
                        return stopped || active;
                    });

                    continue;
                }

                if((!refresh && (sampled_revision == revision)) && (chrono::steady_clock::now() < deadline))
                {
                    wake.wait_until(lock, deadline);
                    continue;
                }

                auto current = revision;
                bool manual = exchange(refresh, false);
                lock.unlock();
                gpu_snapshot_t result;

                try
                {
                    if(!collector || (current != sampled_revision))
                    {
                        collector = make_unique<sampler>();
                    }

                    result = collector->collect_snapshot();
                }
                catch(const exception &)
                {
                    result.failed = true;
                }

                deadline = chrono::steady_clock::now() + INTERVAL;
                sampled_revision = current;
                lock.lock();

                if((!stopped && active) && ((revision == current) && !refresh))
                {
                    result.manual = manual || (snapshot && snapshot->manual);
                    snapshot = move(result);
                }
            }
        }

    public:
        void set_active(bool value, const shared_ptr<implementation> &owner)
        {
            lock_guard lock(gate);

            if(active != value)
            {
                if(value && !started)
                {
                    thread([owner]()
                    {
                        owner->run_sampler();
                    })

                    .detach();
                    started = true;
                }

                active = value;
                revision++;
                snapshot.reset();
                wake.notify_one();
            }
        }

        void request_refresh()
        {
            lock_guard lock(gate);
            refresh = active;
            snapshot.reset();
            wake.notify_one();
        }

        void stop_sampler()
        {
            lock_guard lock(gate);
            stopped = true;
            wake.notify_one();
        }

        optional<gpu_snapshot_t> take_snapshot()
        {
            lock_guard lock(gate);
            return exchange(snapshot, {});
        }

        static void merge_counter(vector<gpu_adapter_t> &adapter_list, gpu_counter_type_t counter_type, wstring_view name, uint64_t memory, double utilization)
        {
            bool adapter_counter = (counter_type == gpu_counter_type_t::adapter_dedicated) || (counter_type == gpu_counter_type_t::adapter_shared);
            uint32_t pid = 0u;
            uint32_t high = 0u;
            uint32_t low = 0u;

            if(!adapter_counter && (!(consume_prefix(name, L"pid_") && read_number(name, pid)) || (pid == 0u)))
            {
                return;
            }

            if(!adapter_counter && !consume_prefix(name, L"_"))
            {
                return;
            }

            if(!(consume_prefix(name, L"luid_") && read_number(name, high, 16u)) || !(consume_prefix(name, L"_") && read_number(name, low, 16u)))
            {
                return;
            }

            auto adapter = ranges::find(adapter_list, combine_identifier(high, low), &gpu_adapter_t::luid);

            if(adapter == adapter_list.end())
            {
                return;
            }

            if(adapter_counter)
            {
                auto &total = (counter_type == gpu_counter_type_t::adapter_dedicated) ? adapter->dedicated : adapter->shared;
                total = total.value_or(0u) + memory;
            }
            else if(counter_type == gpu_counter_type_t::engine)
            {
                uint32_t physical = 0u;
                uint32_t engine = 0u;

                if(!(isfinite(utilization) && (utilization >= 0.0)) || (!(consume_prefix(name, L"_phys_") && read_number(name, physical)) || !(consume_prefix(name, L"_eng_") && read_number(name, engine))))
                {
                    return;
                }

                adapter->process_data_available = true;

                if(name.starts_with(L"_engtype_Copy"))
                {
                    auto &process = get_process_entry(*adapter, pid);
                    process.utilization_copy_available = true;

                    if((utilization > 0.0) && process.copy_channel_set.insert(combine_identifier(physical, engine)).second)
                    {
                        process.utilization_copy += utilization;
                    }
                }
                else if(name.starts_with(L"_engtype_3D"))
                {
                    auto &process = get_process_entry(*adapter, pid);
                    process.utilization_3d_available = true;
                    process.utilization_3d += utilization;
                }
            }
            else
            {
                adapter->process_data_available = true;
                auto &process = get_process_entry(*adapter, pid);
                auto &total = (counter_type == gpu_counter_type_t::dedicated) ? process.dedicated : process.shared;
                auto &available = (counter_type == gpu_counter_type_t::dedicated) ? process.dedicated_available : process.shared_available;
                total += memory;
                available = true;
            }
        }

        static vector<gpu_process_t> group_process_list(const vector<gpu_process_t> &process_list)
        {
            vector<gpu_process_t> result;
            map<wstring, size_t> index_map;

            for(const auto &item : process_list)
            {
                auto name = item.name.empty() ? (L"PID " + to_wstring(item.pid)) : item.name;
                auto [entry, inserted] = index_map.try_emplace(name, result.size());

                if(inserted)
                {
                    auto &group = result.emplace_back();
                    group.name = move(name);
                    group.pid_count = 0u;
                }

                auto &group = result[entry->second];
                add_usage(group, item);
                group.pid_count++;
            }

            return result;
        }

        static bool end_process(uint32_t pid, uint64_t creation_time)
        {
            if(((pid == 0u) || (pid == GetCurrentProcessId())) || (creation_time == 0u))
            {
                return false;
            }

            handle_ptr process(OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
            return (get_creation_time(process.get()) == creation_time) && TerminateProcess(process.get(), 1u);
        }
};

gpu_usage::gpu_usage() : state(make_shared<implementation>())
{
}

gpu_usage::~gpu_usage()
{
    state->stop_sampler();
}

void gpu_usage::set_active(bool value)
{
    state->set_active(value, state);
}

void gpu_usage::request_refresh()
{
    state->request_refresh();
}

optional<gpu_snapshot_t> gpu_usage::take_snapshot()
{
    return state->take_snapshot();
}

void gpu_usage::merge_counter(vector<gpu_adapter_t> &adapter_list, gpu_counter_type_t counter_type, wstring_view name, uint64_t memory, double utilization)
{
    implementation::merge_counter(adapter_list, counter_type, name, memory, utilization);
}

vector<gpu_process_t> gpu_usage::group_process_list(const vector<gpu_process_t> &process_list)
{
    return implementation::group_process_list(process_list);
}

void gpu_usage::sort_process_list(vector<gpu_process_t> &process_list, gpu_column_t column, bool ascending)
{
    auto compare_value = [](const auto &first, const auto &second)
    {
        return (first < second) ? -1 : ((second < first) ? 1 : 0);
    };

    auto compare = [column, compare_value](const gpu_process_t &left, const gpu_process_t &right)
    {
        switch(column)
        {
            case gpu_column_t::name:
            {
                return compare_value(left.name, right.name);
            }

            case gpu_column_t::pid_count:
            {
                return compare_value(tie(left.pid, left.pid_count), tie(right.pid, right.pid_count));
            }

            case gpu_column_t::type:
            {
                return compare_value(tie(left.graphics, left.compute), tie(right.graphics, right.compute));
            }

            case gpu_column_t::copy_channel_count:
            {
                return compare_value(left.copy_channel_set.size(), right.copy_channel_set.size());
            }

            case gpu_column_t::dedicated:
            {
                return compare_value(left.dedicated, right.dedicated);
            }

            case gpu_column_t::shared:
            {
                return compare_value(left.shared, right.shared);
            }

            case gpu_column_t::utilization:
            {
                return compare_value(tie(left.utilization_3d, left.utilization_copy), tie(right.utilization_3d, right.utilization_copy));
            }
        }

        return 0;
    };

    ranges::sort(process_list, [&](const auto &left, const auto &right)
    {
        auto order = compare(left, right);
        return (order == 0) ? (tie(left.name, left.pid) < tie(right.name, right.pid)) : (ascending ? (order < 0) : (order > 0));
    });
}

bool gpu_usage::end_process(uint32_t pid, uint64_t creation_time)
{
    return implementation::end_process(pid, creation_time);
}