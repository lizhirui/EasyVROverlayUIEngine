#include "desktop_language.h"
#include "easyvr/common/error.h"
#include "driver/process/application_environment.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/common/value.h"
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
    easyvr::REQUIRE(static_cast<bool>(source), easyvr::error_key_t::language_pack_unavailable, easyvr::convert_u32str_to_str(path.u32string()));
    easyvr::json document = easyvr::json::parse(source);
    easyvr::REQUIRE(document.is_object(), easyvr::error_key_t::language_pack_object_required, easyvr::convert_u32str_to_str(path.u32string()));
    unordered_map<string, u32string> result;

    for(const auto &[key, value] : document.items())
    {
        easyvr::REQUIRE(value.is_string(), easyvr::error_key_t::language_value_text_required, easyvr::convert_u32str_to_str(path.u32string()) + (string(":") + key));
        result.emplace(key, easyvr::convert_str_to_u32str(value.get<string>()));
    }

    return result;
}

desktop_language::desktop_language()
{
    string preference = get_preferred_ui_language();
    string code = (preference.rfind("zh", 0u) == 0u) ? "zh" : ((preference.rfind("ja", 0u) == 0u) ? "ja" : "en");
    filesystem::path directory = easyvr::get_application_directory() / "desktop_languages";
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
        easyvr::REQUIRE(fallback != english.end(), easyvr::error_key_t::language_key_unavailable, easyvr::convert_u32str_to_str((directory / "en.json").u32string()) + (string(":") + key));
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