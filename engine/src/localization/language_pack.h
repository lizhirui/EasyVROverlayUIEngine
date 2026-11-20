#pragma once

#include "common/text_encoding.h"
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>

using std::u32string;
using std::unordered_map;

class language_pack
{
    private:
        std::filesystem::path directory;
        u32string selected;
        unordered_map<u32string, u32string> translation_map;

        static u32string normalize(const u32string &language);
        std::optional<unordered_map<u32string, u32string>> load(const u32string &code, bool required) const;

    public:
        explicit language_pack(std::filesystem::path directory, const u32string &language = U"en");
        const u32string &get_code() const;
        const u32string *find(const u32string &key) const;
        const unordered_map<u32string, u32string> &get_item_list() const;
        const u32string &get_text(const u32string &key) const;
        void select(const u32string &language);
};