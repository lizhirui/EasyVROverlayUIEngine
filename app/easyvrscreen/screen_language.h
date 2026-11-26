#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

class screen_language
{
    private:
        std::unordered_map<std::u32string, std::u32string> text_map;

        void load_language(std::string_view code);

    public:
        screen_language();
        explicit screen_language(std::string_view code);
        std::u32string get_text(const std::u32string &key) const;
};