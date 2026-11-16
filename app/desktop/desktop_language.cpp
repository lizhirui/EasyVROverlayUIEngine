#include "desktop_language.h"
#include <easyvrui.h>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

using namespace std;

unordered_map<string, u32string> desktop_language::load_language_file(const filesystem::path &path)
{
    ifstream source(path, ios::binary);
    easyvrui::REQUIRE(static_cast<bool>(source), easyvrui::error_key_t::language_pack_unavailable, easyvrui::convert_u32str_to_str(path.u32string()));
    easyvrui::json document = easyvrui::json::parse(source);
    easyvrui::REQUIRE(document.is_object(), easyvrui::error_key_t::language_pack_object_required, easyvrui::convert_u32str_to_str(path.u32string()));
    unordered_map<string, u32string> result;

    for(const auto &[key, value] : document.items())
    {
        easyvrui::REQUIRE(value.is_string(), easyvrui::error_key_t::language_value_text_required, easyvrui::convert_u32str_to_str(path.u32string()) + (string(":") + key));
        result.emplace(key, easyvrui::convert_str_to_u32str(value.get<string>()));
    }

    return result;
}

desktop_language::desktop_language()
{
    string preference = easyvrui::get_preferred_ui_language();
    string code = (preference.rfind("zh", 0u) == 0u) ? "zh" : ((preference.rfind("ja", 0u) == 0u) ? "ja" : "en");
    filesystem::path directory = easyvrui::get_application_directory() / "desktop_languages";
    auto english = load_language_file(directory / "en.json");
    auto selected = english;

    if(code != "en")
    {
        filesystem::path localized = directory / (code + ".json");

        if(filesystem::is_regular_file(localized))
        {
            selected = load_language_file(localized);
        }
    }

    for(size_t index = 0u;index < KEY_LIST.size();index++)
    {
        string key(KEY_LIST[index]);
        auto fallback = english.find(key);
        easyvrui::REQUIRE(fallback != english.end(), easyvrui::error_key_t::language_key_unavailable, easyvrui::convert_u32str_to_str((directory / "en.json").u32string()) + (string(":") + key));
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