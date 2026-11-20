#pragma once

#include <string>
#include <unordered_map>

class ime_language
{
    private:
        std::unordered_map<std::u32string, std::u32string> text_map;

    public:
        ime_language();
        std::u32string get_text(const std::u32string &key) const;
};