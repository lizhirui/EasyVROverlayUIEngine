#include "designer_language.h"
#include "application_support.h"
#include "designer_error.h"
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

designer_language::designer_language() : designer_language(easyvrui::get_preferred_ui_language().substr(0u, 2u))
{
}

designer_language::designer_language(string_view code)
{
    load_language("en");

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

u32string designer_language::get_error_text(const exception &error) const
{
    if(auto failure = dynamic_cast<const designer_error *>(&error))
    {
        auto found = text_map.find(failure->get_key());

        if(failure->get_key().starts_with(U"designer_") && (found != text_map.end()))
        {
            return found->second;
        }
    }

    if(dynamic_cast<const nlohmann::json::exception *>(&error) != nullptr)
    {
        return get_text(U"designer_invalid_file_data");
    }

    return easyvrui::get_user_error_message(error);
}