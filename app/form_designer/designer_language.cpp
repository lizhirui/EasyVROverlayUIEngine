#include "designer_language.h"
#include "application_support.h"
#include <easyvrui.h>
#include "designer_language_data.h"
#include <json.hpp>
#include <algorithm>
#include <string>

using namespace std;

void designer_language::load_language(string_view code)
{
    auto entry = ranges::find_if(DESIGNER_LANGUAGE_DATA, [code](const auto &item)
    {
        return item.first == code;
    });

    FORM_DESIGNER_REQUIRE(entry != ranges::end(DESIGNER_LANGUAGE_DATA), easyvrui::error_key_t::language_pack_unavailable, string(code));
    auto value = nlohmann::json::parse(entry->second);
    FORM_DESIGNER_REQUIRE(value.is_object(), easyvrui::error_key_t::language_pack_object_required, string(code));

    for(auto item = value.begin();item != value.end();item++)
    {
        FORM_DESIGNER_REQUIRE(item.value().is_string(), easyvrui::error_key_t::property_type_mismatch, "designer_language_text");
        text_map.insert_or_assign(form_designer_support::convert_str_to_u32str(item.key()), form_designer_support::convert_str_to_u32str(item.value().get<string>()));
    }
}

designer_language::designer_language()
{
    load_language("en");
    string code = easyvrui::get_preferred_ui_language().substr(0u, 2u);

    if((code == "zh") || (code == "ja"))
    {
        load_language(code);
    }
}

u32string designer_language::get_text(const u32string &key) const
{
    auto found = text_map.find(key);
    return (found == text_map.end()) ? key : found->second;
}