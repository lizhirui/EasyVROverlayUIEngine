#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

class designer_language
{
    private:
        std::unordered_map<std::u32string, std::u32string> text_map;

        void load_language(std::string_view code);

    public:
        designer_language();
        std::u32string get_text(const std::u32string &key) const;
};