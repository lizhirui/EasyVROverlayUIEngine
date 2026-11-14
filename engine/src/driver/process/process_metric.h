#pragma once

#include "process_watch.h"
#include <cstdint>
#include <memory>

struct process_metric_t
{
    uint64_t memory_bytes = 0u;
    double cpu_percent = 0.0;
    double gpu_percent = 0.0;
};

class process_metric
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        process_metric();
        ~process_metric();
        process_metric(const process_metric &) = delete;
        process_metric &operator=(const process_metric &) = delete;
        void refresh();
        process_metric_t get_metric(const process_identity_t &process);
        bool terminate(const process_identity_t &process) const;
};