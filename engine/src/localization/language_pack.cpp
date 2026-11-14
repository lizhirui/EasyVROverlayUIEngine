#include "language_pack.h"
#include "common/value.h"
#include <json.hpp>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <utility>

using namespace std;

language_pack::language_pack(filesystem::path directory, const u32string &language) : directory(move(directory))
{
    select(language);
}

u32string language_pack::normalize(const u32string &language)
{
    u32string result;

    for(char32_t character : language)
    {
        if((character == U'-') || (character == U'_'))
        {
            break;
        }

        if(!((character >= U'A') && (character <= U'Z')) && !((character >= U'a') && (character <= U'z')))
        {
            return U"en";
        }

        result.push_back(((character >= U'A') && (character <= U'Z')) ? (character + (U'a' - U'A')) : character);
    }

    return result.empty() ? U"en" : result;
}

unordered_map<u32string, u32string> language_pack::load(const filesystem::path &path) const
{
    string path_text = convert_u32str_to_str(path.u32string());
    ifstream stream(path, ios::binary);
    REQUIRE(stream.good(), error_key_t::language_pack_unavailable, path_text);
    auto document = json::parse(stream, nullptr, false);
    REQUIRE(document.is_object(), error_key_t::language_pack_object_required, path_text);
    unordered_map<u32string, u32string> result;

    for(const auto &[key, value] : document.items())
    {
        REQUIRE(value.is_string(), error_key_t::language_value_text_required, key);
        result.emplace(convert_str_to_u32str(key), convert_str_to_u32str(value.get<string>()));
    }

    return result;
}

void language_pack::select(const u32string &language)
{
    auto next = load(directory / "en.json");
    u32string next_code = U"en";
    u32string candidate = normalize(language);
    auto path = directory / (convert_u32str_to_str(candidate) + ".json");

    if((candidate != U"en") && filesystem::is_regular_file(path))
    {
        auto translated = load(path);

        for(auto &[key, value] : translated)
        {
            next.insert_or_assign(key, move(value));
        }

        next_code = candidate;
    }

    selected = move(next_code);
    translation_map.swap(next);
}

const u32string &language_pack::get_code() const
{
    return selected;
}

const u32string *language_pack::find(const u32string &key) const
{
    auto found = translation_map.find(key);
    return (found == translation_map.end()) ? nullptr : &found->second;
}

const unordered_map<u32string, u32string> &language_pack::get_item_list() const
{
    return translation_map;
}

const u32string &language_pack::get_text(const u32string &key) const
{
    auto found = translation_map.find(key);
    bool available = found != translation_map.end();
    REQUIRE(available, error_key_t::language_key_unavailable, convert_u32str_to_str(key));
    return found->second;
}