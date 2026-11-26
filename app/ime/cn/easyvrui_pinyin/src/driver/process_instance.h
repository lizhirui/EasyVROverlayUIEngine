#pragma once

#include <memory>
#include <filesystem>

class process_instance
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit process_instance(const std::filesystem::path &directory, const wchar_t *name = L".easyvrui.lock");
        ~process_instance();
        process_instance(const process_instance &) = delete;
        process_instance &operator=(const process_instance &) = delete;
        bool get_acquired() const;
};