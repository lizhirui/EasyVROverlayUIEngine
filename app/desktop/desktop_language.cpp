#include "desktop_language.h"
#include "desktop_language_data.h"
#include <json.hpp>
#include <algorithm>
#include "application_support.h"
#include <easyvrui.h>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

using namespace std;

unordered_map<string, u32string> desktop_language::load_language_file(string_view code)
{
    auto entry = ranges::find_if(DESKTOP_LANGUAGE_DATA, [code](const auto &item)
    {
        return item.first == code;
    });

    DESKTOP_REQUIRE(entry != ranges::end(DESKTOP_LANGUAGE_DATA), easyvrui::error_key_t::language_pack_unavailable, string(code));
    auto document = nlohmann::json::parse(entry->second);
    DESKTOP_REQUIRE(document.is_object(), easyvrui::error_key_t::language_pack_object_required, string(code));
    unordered_map<string, u32string> result;

    for(const auto &[key, value] : document.items())
    {
        DESKTOP_REQUIRE(value.is_string(), easyvrui::error_key_t::language_value_text_required, string(code) + (string(":") + key));
        result.emplace(key, desktop_support::convert_str_to_u32str(value.get<string>()));
    }

    return result;
}

desktop_language::desktop_language()
{
    string preference = easyvrui::get_preferred_ui_language();
    string code = (preference.rfind("zh", 0u) == 0u) ? "zh" : ((preference.rfind("ja", 0u) == 0u) ? "ja" : "en");
    auto english = load_language_file("en");
    auto selected = (code == "en") ? english : load_language_file(code);

    for(size_t index = 0u;index < KEY_LIST.size();index++)
    {
        string key(KEY_LIST[index]);
        auto fallback = english.find(key);
        DESKTOP_REQUIRE(fallback != english.end(), easyvrui::error_key_t::language_key_unavailable, string("en") + (string(":") + key));
        auto found = selected.find(key);
        text_list[index] = (found == selected.end()) ? fallback->second : found->second;
    }
}

const u32string &desktop_language::get_text(desktop_text_key_t key) const
{
    size_t index = static_cast<size_t>(key);

    if(index >= text_list.size())
    {
        throw out_of_range("Desktop language key is invalid");
    }

    return text_list[index];
}