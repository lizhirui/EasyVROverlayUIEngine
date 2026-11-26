#pragma once

#include <filesystem>
#include <memory>

class configuration_lock
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit configuration_lock(const std::filesystem::path &path);
        ~configuration_lock();
};