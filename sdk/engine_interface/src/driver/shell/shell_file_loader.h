#pragma once

#include "shell_catalog.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    struct shell_file_entry_t
    {
        std::filesystem::path path;
        size_t index = 0u;
        bool directory = false;
        bool place = false;
        shell_item_info_t information;
        std::wstring modified_text;
        std::wstring size_text;
    };

    enum class shell_file_batch_type_t
    {
        entry_base,
        entry_detail,
        entry_failed,
        place_base,
        place_detail,
        place_failed
    };

    struct shell_file_batch_t
    {
        shell_file_batch_type_t type = shell_file_batch_type_t::entry_base;
        uint64_t generation = 0u;
        std::filesystem::path directory;
        std::shared_ptr<const std::vector<shell_file_entry_t>> entry_list;
        bool complete = false;
        bool skipped = false;
    };

    struct shell_file_provider_t
    {
        std::function<std::vector<shell_file_entry_t>(const std::filesystem::path &, const std::function<bool()> &)> read_directory;
        std::function<std::vector<shell_file_entry_t>()> read_place;
        std::function<shell_file_entry_t(const shell_file_entry_t &)> read_detail;
    };

    class shell_file_loader
    {
        private:
            class implementation;
            std::shared_ptr<implementation> state;

        public:
            using dispatcher_t = std::function<void(std::function<void()>)>;
            using receiver_t = std::function<void(const shell_file_batch_t &)>;

            shell_file_loader(dispatcher_t dispatcher, receiver_t receiver, shell_file_provider_t provider = {});
            ~shell_file_loader();
            shell_file_loader(const shell_file_loader &) = delete;
            shell_file_loader &operator=(const shell_file_loader &) = delete;
            uint64_t request_directory(const std::filesystem::path &directory);
            uint64_t request_place_list();
            void cancel_request();
            std::weak_ptr<uint8_t> get_lifetime_token() const;
    };
}