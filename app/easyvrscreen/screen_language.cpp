#include "screen_language.h"
#include "application_support.h"
#include "screen_language_data.h"
#include <easyvrui/application.h>
#include <json.hpp>
#include <algorithm>
#include <string>

using namespace std;

void screen_language::load_language(string_view code)
{
    auto entry = ranges::find_if(SCREEN_LANGUAGE_DATA, [code](const auto &item)
    {
        return item.first == code;
    });

    EASYVRSCREEN_REQUIRE(entry != ranges::end(SCREEN_LANGUAGE_DATA), easyvrui::error_key_t::language_pack_unavailable, string(code));
    auto value = nlohmann::json::parse(entry->second);
    EASYVRSCREEN_REQUIRE(value.is_object(), easyvrui::error_key_t::language_pack_object_required, string(code));

    for(const auto &[key, text] : value.items())
    {
        EASYVRSCREEN_REQUIRE(text.is_string(), easyvrui::error_key_t::language_value_text_required, string(code) + (":" + key));
        text_map.insert_or_assign(screen_support::convert_str_to_u32str(key), screen_support::convert_str_to_u32str(text.get<string>()));
    }
}

screen_language::screen_language() : screen_language(easyvrui::get_preferred_ui_language())
{
}

screen_language::screen_language(string_view code)
{
    load_language("en");
    code = code.substr(0u, 2u);

    if((code == "zh") || (code == "ja"))
    {
        load_language(code);
    }
}

u32string screen_language::get_text(const u32string &key) const
{
    auto found = text_map.find(key);
    return (found == text_map.end()) ? key : found->second;
}