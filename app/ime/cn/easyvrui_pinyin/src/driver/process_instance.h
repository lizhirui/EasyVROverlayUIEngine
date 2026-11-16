#pragma once

#include <memory>
#include <string>

class process_instance
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit process_instance(const std::u32string &name);
        ~process_instance();
        process_instance(const process_instance &) = delete;
        process_instance &operator=(const process_instance &) = delete;
        bool get_acquired() const;
};