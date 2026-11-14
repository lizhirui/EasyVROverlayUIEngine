#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

class task_manager_language
{
    private:
        std::unordered_map<std::u32string, std::u32string> text_map;

        static std::unordered_map<std::u32string, std::u32string> load_language(const std::filesystem::path &path);

    public:
        task_manager_language();
        std::u32string get_text(const std::u32string &key) const;
};