#include "ime_configuration.h"
#include "common/error.h"
#include "common/protocol_key.h"
#include "common/text_encoding.h"
#include "driver/process/application_environment.h"
#include "serialization/json_encode.h"
#include <json.hpp>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

using namespace std;

ime_configuration::ime_configuration(const filesystem::path &path, const string &default_language) : path(path), language(default_language)
{
    error_code error;
    bool exists = filesystem::exists(path, error);
    auto encoded_path = path.u8string();
    const string PATH_TEXT(reinterpret_cast<const char *>(encoded_path.data()), encoded_path.size());
    REQUIRE(!error, error_key_t::configuration_read_failed, PATH_TEXT);

    if(!exists)
    {
        language = default_language.substr(0u, default_language.find_first_of("-_"));

        for(char &character : language)
        {
            character = static_cast<char>(tolower(static_cast<uint8_t>(character)));
        }

        return;
    }

    ifstream input(path, ios::binary);
    REQUIRE(input.is_open(), error_key_t::configuration_read_failed, PATH_TEXT);
    nlohmann::json value;

    try
    {
        value = nlohmann::json::parse(input);
    }
    catch(const nlohmann::json::exception &error)
    {
        fail(error_key_t::configuration_invalid, PATH_TEXT, source_location::current(), error.what());
    }

    const string CONFIG_KEY_NAME(get_common_key(common_key_t::name));
    const string CONFIG_KEY_LANGUAGE(get_common_key(common_key_t::language));
    REQUIRE((value.is_object() && value.contains(CONFIG_KEY_NAME)) && value.contains(CONFIG_KEY_LANGUAGE), error_key_t::configuration_invalid, PATH_TEXT);
    REQUIRE(value.at(CONFIG_KEY_NAME).is_string() && value.at(CONFIG_KEY_LANGUAGE).is_string(), error_key_t::configuration_invalid, PATH_TEXT);
    name = convert_str_to_u32str(value.at(CONFIG_KEY_NAME).get<string>());
    language = value.at(CONFIG_KEY_LANGUAGE).get<string>();
    REQUIRE(!name.empty() && !language.empty(), error_key_t::configuration_invalid, PATH_TEXT);
    convert_str_to_u32str(language);
}

const u32string &ime_configuration::get_name() const
{
    return name;
}

const string &ime_configuration::get_language() const
{
    return language;
}

void ime_configuration::set_default(const u32string &value, const string &language_value)
{
    REQUIRE(!value.empty() && !language_value.empty(), error_key_t::input_provider_configuration_invalid, string{});
    convert_str_to_u32str(language_value);
    nlohmann::json configuration{{get_common_key(common_key_t::name), convert_u32str_to_str(value)}, {get_common_key(common_key_t::language), language_value}};
    write_configuration_file(path, encode_json(configuration));
    name = value;
    language = language_value;
}