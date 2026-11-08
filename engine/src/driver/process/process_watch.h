#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <memory>

using std::unique_ptr;

struct process_identity_t
{
    uint32_t id = 0u;
    uint64_t created = 0u;

    bool operator==(const process_identity_t &other) const = default;
};

class process_watch
{
    private:
        class implementation;
        unique_ptr<implementation> state;

    public:
        explicit process_watch(uint32_t pid);
        process_watch(const std::filesystem::path &executable, const std::vector<std::u32string> &argument_list);
        process_watch(const process_watch &) = delete;
        ~process_watch();
        process_watch &operator=(const process_watch &) = delete;
        bool is_alive() const;
        bool terminate() noexcept;
        std::filesystem::path get_executable_path() const;
        uint32_t get_pid() const;
        uint64_t get_creation_time() const;
};