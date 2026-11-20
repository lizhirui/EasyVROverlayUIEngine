#include "file_manager_language.h"
#include "file_manager_language_data.h"
#include <json.hpp>
#include <algorithm>
#include "../application_support.h"
#include <easyvrui.h>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

void file_manager_language::load_language(string_view code)
{
    auto entry = ranges::find_if(FILE_MANAGER_LANGUAGE_DATA, [code](const auto &item)
    {
        return item.first == code;
    });

    FILE_MANAGER_REQUIRE(entry != ranges::end(FILE_MANAGER_LANGUAGE_DATA), easyvrui::error_key_t::language_pack_unavailable, string(code));
    auto value = nlohmann::json::parse(entry->second);
    FILE_MANAGER_REQUIRE(value.is_object(), easyvrui::error_key_t::language_pack_object_required, string(code));

    for(auto iterator = value.begin();iterator != value.end();iterator++)
    {
        FILE_MANAGER_REQUIRE(iterator.value().is_string(), easyvrui::error_key_t::language_value_text_required, string(code) + (string(":") + iterator.key()));
        text_map.insert_or_assign(iterator.key(), file_manager_support::convert_str_to_u32str(iterator.value().get<string>()));
    }
}

file_manager_language::file_manager_language()
{
    load_language("en");
    string code = easyvrui::get_preferred_ui_language().substr(0u, 2u);

    if((code == "zh") || (code == "ja"))
    {
        load_language(code);
    }
}

u32string file_manager_language::get_text(const string &key, const vector<u32string> &argument_list) const
{
    auto iterator = text_map.find(key);

    if(iterator == text_map.end())
    {
        return file_manager_support::convert_str_to_u32str(key);
    }

    return file_manager_support::format_text(iterator->second, argument_list);
}