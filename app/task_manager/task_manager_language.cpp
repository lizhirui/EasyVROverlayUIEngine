#include "task_manager_language.h"
#include "easyvr/common/error.h"
#include "driver/process/application_environment.h"
#include "easyvr/common/text_encoding.h"
#include <json.hpp>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

using namespace std;

unordered_map<u32string, u32string> task_manager_language::load_language(const filesystem::path &path)
{
    ifstream source(path, ios::binary);
    easyvr::REQUIRE(source.is_open(), easyvr::error_key_t::language_pack_unavailable, easyvr::convert_u32str_to_str(path.u32string()));
    nlohmann::json value = nlohmann::json::parse(source);
    easyvr::REQUIRE(value.is_object(), easyvr::error_key_t::language_pack_object_required, easyvr::convert_u32str_to_str(path.u32string()));
    unordered_map<u32string, u32string> result;

    for(auto iterator = value.begin();iterator != value.end();iterator++)
    {
        easyvr::REQUIRE(iterator.value().is_string(), easyvr::error_key_t::language_value_text_required, easyvr::convert_u32str_to_str(path.u32string()) + (string(":") + iterator.key()));
        result.emplace(easyvr::convert_str_to_u32str(iterator.key()), easyvr::convert_str_to_u32str(iterator.value().get<string>()));
    }

    return result;
}

task_manager_language::task_manager_language()
{
    filesystem::path directory = easyvr::get_application_directory() / "task_manager_languages";
    text_map = load_language(directory / "en.json");
    string language = get_preferred_ui_language();
    string code = language.substr(0u, 2u);

    if((code != "zh") && (code != "ja"))
    {
        return;
    }

    auto localized = load_language(directory / (code + ".json"));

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