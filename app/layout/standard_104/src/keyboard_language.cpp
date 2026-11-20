#include "keyboard_language.h"
#include "application_support.h"
#include <easyvrui.h>
#include "standard_104_language_data.h"
#include <json.hpp>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <utility>

using namespace std;

unordered_map<u32string, u32string> keyboard_language::load_language(string_view code)
{
    auto entry = ranges::find_if(STANDARD_104_LANGUAGE_DATA, [code](const auto &item)
    {
        return item.first == code;
    });

    KEYBOARD_LAYOUT_REQUIRE(entry != ranges::end(STANDARD_104_LANGUAGE_DATA), easyvrui::error_key_t::language_pack_unavailable, string(code));
    auto document = nlohmann::json::parse(entry->second);
    KEYBOARD_LAYOUT_REQUIRE(document.is_object(), easyvrui::error_key_t::language_pack_object_required, string(code));
    unordered_map<u32string, u32string> result;

    for(const auto &[key, value] : document.items())
    {
        KEYBOARD_LAYOUT_REQUIRE(value.is_string(), easyvrui::error_key_t::language_value_text_required, key);
        auto text = value.get<string>();
        KEYBOARD_LAYOUT_REQUIRE(!text.empty(), easyvrui::error_key_t::language_key_unavailable, key);
        result.emplace(keyboard_layout_support::convert_str_to_u32str(key), keyboard_layout_support::convert_str_to_u32str(text));
    }

    return result;
}

keyboard_language::keyboard_language()
{
    select_language(keyboard_layout_support::convert_str_to_u32str(easyvrui::get_preferred_ui_language()));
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

    auto next = load_language("en");

    for(string_view key : KEY_LIST)
    {
        auto found = next.find(keyboard_layout_support::convert_str_to_u32str(string(key)));
        KEYBOARD_LAYOUT_REQUIRE(found != next.end(), easyvrui::error_key_t::language_key_unavailable, string(key));
    }

    if(code != "en")
    {
        for(auto &[key, value] : load_language(code))
        {
            next.insert_or_assign(key, move(value));
        }
    }

    text_map.swap(next);
}

u32string keyboard_language::get_text(const u32string &key) const
{
    auto found = text_map.find(key);
    KEYBOARD_LAYOUT_REQUIRE(found != text_map.end(), easyvrui::error_key_t::language_key_unavailable, keyboard_layout_support::convert_u32str_to_str(key));
    return found->second;
}