#include "designer_language.h"
#include "driver/process/application_environment.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include <json.hpp>
#include <filesystem>
#include <fstream>
#include <string>

using namespace std;

void designer_language::load_language(const filesystem::path &path)
{
    ifstream source(path, ios::binary);

    if(!source.is_open())
    {
        return;
    }

    auto value = nlohmann::json::parse(source);
    REQUIRE(value.is_object(), easyvr::error_key_t::property_type_mismatch, "designer_language_object");

    for(auto item = value.begin();item != value.end();item++)
    {
        REQUIRE(item.value().is_string(), easyvr::error_key_t::property_type_mismatch, "designer_language_text");
        text_map.insert_or_assign(easyvr::convert_str_to_u32str(item.key()), easyvr::convert_str_to_u32str(item.value().get<string>()));
    }
}

designer_language::designer_language()
{
    auto directory = easyvr::get_application_directory() / "form_designer_languages";
    load_language(directory / "en.json");
    string code = get_preferred_ui_language().substr(0u, 2u);

    if((code == "zh") || (code == "ja"))
    {
        load_language(directory / (code + ".json"));
    }
}

u32string designer_language::get_text(const u32string &key) const
{
    auto found = text_map.find(key);
    return (found == text_map.end()) ? key : found->second;
}