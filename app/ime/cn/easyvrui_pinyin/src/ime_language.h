#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>

class ime_language
{
    private:
        static constexpr char RESOURCE_DIRECTORY[] = "chinese_pinyin_languages";
        static constexpr std::array<std::string_view, 2u> KEY_LIST{"ime_previous_page", "ime_next_page"};
        std::unordered_map<std::u32string, std::u32string> text_map;

        static std::unordered_map<std::u32string, std::u32string> load_language(const std::filesystem::path &path);

    public:
        ime_language();
        void select_language(const std::u32string &language);
        std::u32string get_text(const std::u32string &key) const;
};