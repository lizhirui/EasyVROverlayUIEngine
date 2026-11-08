#include "language_pack.h"
#include "common/text_encoding.h"
#include "driver/process/application_environment.h"
#include <json.hpp>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <source_location>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#define REQUIRE_LANGUAGE_VALUE(condition, key, detail) require_language_value((condition), #condition, key, detail)

namespace easyvr
{
    using namespace std;

    u32string language_pack::get_language_code(const u32string &language)
    {
        u32string code;

        for(char32_t character : language)
        {
            if((character == U'-') || (character == U'_'))
            {
                break;
            }

            if(((character < U'A') || (character > U'Z')) && ((character < U'a') || (character > U'z')))
            {
                return ENGLISH_LANGUAGE;
            }

            code += ((character >= U'A') && (character <= U'Z')) ? static_cast<char32_t>(character + (U'a' - U'A')) : character;
        }

        return code.empty() ? u32string(ENGLISH_LANGUAGE) : code;
    }

    void language_pack::require_language_value(bool condition, string_view expression, error_key_t key, const string &detail, const source_location &location)
    {
        if(!condition)
        {
            throw engine_error(key, vector<string>{detail}, location, expression, false);
        }
    }

    unordered_map<u32string, u32string> language_pack::load_language(const filesystem::path &path)
    {
        ifstream stream(path, ios::binary);
        REQUIRE_LANGUAGE_VALUE(stream.good(), error_key_t::language_pack_unavailable, path.string());
        auto document = nlohmann::json::parse(stream, nullptr, false);
        REQUIRE_LANGUAGE_VALUE(document.is_object(), error_key_t::language_pack_object_required, path.string());
        unordered_map<u32string, u32string> result;

        for(const auto &[key, value] : document.items())
        {
            REQUIRE_LANGUAGE_VALUE(value.is_string(), error_key_t::language_value_text_required, key);
            result.emplace(convert_str_to_u32str(key), convert_str_to_u32str(value.get<string>()));
        }

        return result;
    }

    language_pack::language_pack()
    {
        select_language(convert_str_to_u32str(get_preferred_ui_language()));
    }

    language_pack &language_pack::get_current()
    {
        static language_pack language;
        return language;
    }

    void language_pack::select_language(const u32string &language)
    {
        auto code = get_language_code(language);
        auto directory = get_framework_resource_directory();
        auto next = load_language(directory / (convert_u32str_to_str(ENGLISH_LANGUAGE) + LANGUAGE_FILE_EXTENSION));
        auto path = directory / (convert_u32str_to_str(code) + LANGUAGE_FILE_EXTENSION);

        if((code != ENGLISH_LANGUAGE) && filesystem::is_regular_file(path))
        {
            auto localized = load_language(path);

            for(auto &[key, value] : localized)
            {
                next.insert_or_assign(key, move(value));
            }
        }
        else
        {
            code = ENGLISH_LANGUAGE;
        }

        lock_guard lock(gate);
        selected_code = move(code);
        value_map.swap(next);
    }

    string language_pack::get_code() const
    {
        lock_guard lock(gate);
        return convert_u32str_to_str(selected_code);
    }

    u32string language_pack::get_text(const u32string &key) const
    {
        lock_guard lock(gate);
        auto found = value_map.find(key);
        return (found == value_map.end()) ? key : found->second;
    }

    string language_pack::get_message(const string &key, const vector<string> &argument_list) const
    {
        vector<u32string> value_list;
        value_list.reserve(argument_list.size());

        for(const string &argument : argument_list)
        {
            value_list.push_back(convert_str_to_u32str(argument));
        }

        return convert_u32str_to_str(format_text(get_text(convert_str_to_u32str(key)), value_list));
    }
}

#undef REQUIRE_LANGUAGE_VALUE