#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

enum class gpu_counter_type_t
{
    dedicated,
    shared,
    engine,
    adapter_dedicated,
    adapter_shared
};

enum class gpu_column_t
{
    name,
    pid_count,
    type,
    copy_channel_count,
    dedicated,
    shared,
    utilization
};

struct gpu_process_t
{
    std::wstring name;
    uint32_t pid = 0u;
    uint64_t creation_time = 0u;
    size_t pid_count = 1u;
    bool graphics = false;
    bool compute = false;
    uint64_t dedicated = 0u;
    uint64_t shared = 0u;
    double utilization_3d = 0.0;
    double utilization_copy = 0.0;
    std::set<uint64_t> copy_channel_set;
    bool dedicated_available = false;
    bool shared_available = false;
    bool utilization_3d_available = false;
    bool utilization_copy_available = false;
};

struct gpu_adapter_t
{
    std::wstring name;
    uint64_t luid = 0u;
    bool nvidia = false;
    bool graphics_available = false;
    bool compute_available = false;
    bool process_data_available = false;
    uint64_t dedicated_capacity = 0u;
    uint64_t shared_capacity = 0u;
    uint64_t dedicated_budget = 0u;
    uint64_t shared_budget = 0u;
    uint64_t local_process_usage = 0u;
    uint64_t non_local_process_usage = 0u;
    std::optional<uint64_t> dedicated;
    std::optional<uint64_t> shared;
    std::vector<gpu_process_t> process_list;
};

struct gpu_snapshot_t
{
    std::vector<gpu_adapter_t> adapter_list;
    bool failed = false;
    bool manual = false;
};

class gpu_usage
{
    private:
        class implementation;
        std::shared_ptr<implementation> state;

    public:
        gpu_usage();
        gpu_usage(const gpu_usage &) = delete;
        gpu_usage &operator=(const gpu_usage &) = delete;
        ~gpu_usage();
        void set_active(bool value);
        void request_refresh();
        std::optional<gpu_snapshot_t> take_snapshot();
        static void merge_counter(std::vector<gpu_adapter_t> &adapter_list, gpu_counter_type_t counter_type, std::wstring_view name, uint64_t memory, double utilization);
        static std::vector<gpu_process_t> group_process_list(const std::vector<gpu_process_t> &process_list);
        static void sort_process_list(std::vector<gpu_process_t> &process_list, gpu_column_t column, bool ascending);
        static bool end_process(uint32_t pid, uint64_t creation_time);
};