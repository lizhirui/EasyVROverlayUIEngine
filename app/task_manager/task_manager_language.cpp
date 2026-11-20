#include "task_manager_language.h"
#include "application_support.h"
#include <easyvrui.h>
#include "task_manager_language_data.h"
#include <json.hpp>
#include <algorithm>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

using namespace std;

unordered_map<u32string, u32string> task_manager_language::load_language(string_view code)
{
    auto entry = ranges::find_if(TASK_MANAGER_LANGUAGE_DATA, [code](const auto &item)
    {
        return item.first == code;
    });

    TASK_MANAGER_REQUIRE(entry != ranges::end(TASK_MANAGER_LANGUAGE_DATA), easyvrui::error_key_t::language_pack_unavailable, string(code));
    auto value = nlohmann::json::parse(entry->second);
    TASK_MANAGER_REQUIRE(value.is_object(), easyvrui::error_key_t::language_pack_object_required, string(code));
    unordered_map<u32string, u32string> result;

    for(auto iterator = value.begin();iterator != value.end();iterator++)
    {
        TASK_MANAGER_REQUIRE(iterator.value().is_string(), easyvrui::error_key_t::language_value_text_required, string(code) + (string(":") + iterator.key()));
        result.emplace(task_manager_support::convert_str_to_u32str(iterator.key()), task_manager_support::convert_str_to_u32str(iterator.value().get<string>()));
    }

    return result;
}

task_manager_language::task_manager_language()
{
    text_map = load_language("en");
    string language = easyvrui::get_preferred_ui_language();
    string code = language.substr(0u, 2u);

    if((code != "zh") && (code != "ja"))
    {
        return;
    }

    auto localized = load_language(code);

    for(auto &[key, text] : localized)
    {
        text_map.insert_or_assign(move(key), move(text));
    }
}

u32string task_manager_language::get_text(const u32string &key) const
{
    auto iterator = text_map.find(key);

    if(iterator == text_map.end())
    {
        throw out_of_range("Task Manager language key is unavailable");
    }

    return iterator->second;
}