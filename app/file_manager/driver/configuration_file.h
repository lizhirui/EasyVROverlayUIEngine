#pragma once

#include <filesystem>
#include <memory>
#include <string_view>

class configuration_file
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit configuration_file(const std::filesystem::path &path);
        ~configuration_file();
        void replace_file(std::string_view content);
};