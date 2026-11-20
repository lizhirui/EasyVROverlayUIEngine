#include "ime_language.h"
#include "application_support.h"
#include <easyvrui.h>
#include "japanese_language_data.h"
#include <json.hpp>
#include <string>

using namespace std;

ime_language::ime_language()
{
    auto document = nlohmann::json::parse(JAPANESE_JA_JSON);
    JAPANESE_IME_REQUIRE(document.is_object(), easyvrui::error_key_t::language_pack_object_required, "ja");

    for(const auto &[key, value] : document.items())
    {
        JAPANESE_IME_REQUIRE(value.is_string(), easyvrui::error_key_t::language_value_text_required, key);
        auto text = value.get<string>();
        JAPANESE_IME_REQUIRE(!text.empty(), easyvrui::error_key_t::language_key_unavailable, key);
        text_map.emplace(japanese_ime_support::convert_str_to_u32str(key), japanese_ime_support::convert_str_to_u32str(text));
    }
}

u32string ime_language::get_text(const u32string &key) const
{
    auto found = text_map.find(key);
    JAPANESE_IME_REQUIRE(found != text_map.end(), easyvrui::error_key_t::language_key_unavailable, japanese_ime_support::convert_u32str_to_str(key));
    return found->second;
}