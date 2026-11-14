#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

class designer_language
{
    private:
        std::unordered_map<std::u32string, std::u32string> text_map;

        void load_language(const std::filesystem::path &path);

    public:
        designer_language();
        std::u32string get_text(const std::u32string &key) const;
};