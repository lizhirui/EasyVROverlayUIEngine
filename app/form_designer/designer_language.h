#pragma once

#include <exception>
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
        explicit designer_language(std::string_view code);
        std::u32string get_text(const std::u32string &key) const;
        std::u32string get_error_text(const std::exception &error) const;
};