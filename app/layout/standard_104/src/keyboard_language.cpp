#include "keyboard_language.h"
#include <easyvrui.h>
#include <json.hpp>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <utility>

using namespace std;

unordered_map<u32string, u32string> keyboard_language::load_language(const filesystem::path &path)
{
    ifstream stream(path, ios::binary);
    easyvrui::REQUIRE(stream.good(), easyvrui::error_key_t::language_pack_unavailable, path.string());
    auto document = nlohmann::json::parse(stream, nullptr, false);
    easyvrui::REQUIRE(document.is_object(), easyvrui::error_key_t::language_pack_object_required, path.string());
    unordered_map<u32string, u32string> result;

    for(const auto &[key, value] : document.items())
    {
        easyvrui::REQUIRE(value.is_string(), easyvrui::error_key_t::language_value_text_required, key);
        auto text = value.get<string>();
        easyvrui::REQUIRE(!text.empty(), easyvrui::error_key_t::language_key_unavailable, key);
        result.emplace(easyvrui::convert_str_to_u32str(key), easyvrui::convert_str_to_u32str(text));
    }

    return result;
}

keyboard_language::keyboard_language()
{
    select_language(easyvrui::convert_str_to_u32str(easyvrui::get_preferred_ui_language()));
}

void keyboard_language::select_language(const u32string &language)
{
    string code;

    for(char32_t scalar : language)
    {
        if((scalar == U'-') || (scalar == U'_'))
        {
            break;
        }

        if((scalar >= U'A') && (scalar <= U'Z'))
        {
            scalar += U'a' - U'A';
        }

        if((scalar < U'a') || (scalar > U'z'))
        {
            code.clear();
            break;
        }

        code += static_cast<char>(scalar);
    }

    if((code != "zh") && (code != "ja"))
    {
        code = "en";
    }

    const auto DIRECTORY = easyvrui::get_application_directory() / RESOURCE_DIRECTORY;
    auto next = load_language(DIRECTORY / "en.json");

    for(string_view key : KEY_LIST)
    {
        auto found = next.find(easyvrui::convert_str_to_u32str(string(key)));
        easyvrui::REQUIRE(found != next.end(), easyvrui::error_key_t::language_key_unavailable, string(key));
    }

    auto localized = DIRECTORY / (code + ".json");

    if((code != "en") && filesystem::is_regular_file(localized))
    {
        for(auto &[key, value] : load_language(localized))
        {
            next.insert_or_assign(key, move(value));
        }
    }

    text_map.swap(next);
}

u32string keyboard_language::get_text(const u32string &key) const
{
    auto found = text_map.find(key);
    easyvrui::REQUIRE(found != text_map.end(), easyvrui::error_key_t::language_key_unavailable, easyvrui::convert_u32str_to_str(key));
    return found->second;
}