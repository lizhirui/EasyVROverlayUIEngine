#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

class file_manager_language
{
    private:
        std::unordered_map<std::string, std::u32string> text_map;

        void load_language(const std::filesystem::path &path);

    public:
        explicit file_manager_language(const std::filesystem::path &executable_directory);
        std::u32string get_text(const std::string &key, const std::vector<std::u32string> &argument_list = {}) const;
};