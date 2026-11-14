#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>

class keyboard_language
{
    private:
        static constexpr char RESOURCE_DIRECTORY[] = "standard_104_languages";
        static constexpr std::array<std::string_view, 5u> KEY_LIST{"keyboard_title", "keyboard_font", "keyboard_cut", "keyboard_copy", "keyboard_paste"};
        std::unordered_map<std::u32string, std::u32string> text_map;

        static std::unordered_map<std::u32string, std::u32string> load_language(const std::filesystem::path &path);

    public:
        keyboard_language();
        void select_language(const std::u32string &language);
        std::u32string get_text(const std::u32string &key) const;
};