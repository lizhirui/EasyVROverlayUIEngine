#pragma once

#include "design_file.h"
#include <exception>
#include <functional>
#include <memory>

struct design_file_watch_t
{
    uint64_t page = 0u;
    uint64_t revision = 0u;
    std::filesystem::path path;
    std::optional<design_file_fingerprint_t> fingerprint;
};

struct design_file_change_t
{
    design_file_watch_t watch;
    std::optional<design_file_snapshot_t> snapshot;
    std::exception_ptr error;
};

class design_file_monitor
{
    private:
        class implementation;
        std::shared_ptr<implementation> state;

        static design_file_change_t read_change(design_file_watch_t watch, bool debounce);

    public:
        using receiver_t = std::function<void(design_file_change_t)>;

        design_file_monitor();
        ~design_file_monitor();
        void set_watch_list(std::vector<design_file_watch_t> watch_list, receiver_t receiver, bool check_now);
        void stop_monitor();
        static void request_check(design_file_watch_t watch, receiver_t receiver);
};