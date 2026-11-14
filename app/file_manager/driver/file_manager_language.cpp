#include "file_manager_language.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/common/value.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

void file_manager_language::load_language(const filesystem::path &path)
{
    ifstream input(path, ios::binary);
    easyvr::REQUIRE(static_cast<bool>(input), easyvr::error_key_t::language_pack_unavailable, easyvr::convert_u32str_to_str(path.u32string()));
    easyvr::json value;
    input >> value;
    easyvr::REQUIRE(value.is_object(), easyvr::error_key_t::language_pack_object_required, easyvr::convert_u32str_to_str(path.u32string()));

    for(auto iterator = value.begin();iterator != value.end();iterator++)
    {
        easyvr::REQUIRE(iterator.value().is_string(), easyvr::error_key_t::language_value_text_required, easyvr::convert_u32str_to_str(path.u32string()) + (string(":") + iterator.key()));
        text_map.insert_or_assign(iterator.key(), easyvr::convert_str_to_u32str(iterator.value().get<string>()));
    }
}

file_manager_language::file_manager_language(const filesystem::path &executable_directory)
{
    filesystem::path directory = executable_directory / L"file_manager_languages";
    load_language(directory / L"en.json");
    uint16_t primary = PRIMARYLANGID(GetUserDefaultUILanguage());

    if(primary == LANG_CHINESE)
    {
        load_language(directory / L"zh.json");
    }
    else if(primary == LANG_JAPANESE)
    {
        load_language(directory / L"ja.json");
    }
}

u32string file_manager_language::get_text(const string &key, const vector<u32string> &argument_list) const
{
    auto iterator = text_map.find(key);

    if(iterator == text_map.end())
    {
        return easyvr::convert_str_to_u32str(key);
    }

    return easyvr::format_text(iterator->second, argument_list);
}