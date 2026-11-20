#include "language_pack.h"
#include "easyvrui/application.h"
#include "common/text_encoding.h"
#include "sdk_language_data.h"
#include <json.hpp>
#include <algorithm>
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

namespace easyvrui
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

    optional<unordered_map<u32string, u32string>> language_pack::load_language(const u32string &code, bool required) const
    {
        string locale = convert_u32str_to_str(code);
        string name = locale + LANGUAGE_FILE_EXTENSION;
        nlohmann::json document;

        if(directory.empty())
        {
            auto entry = ranges::find_if(SDK_LANGUAGE_DATA, [&locale](const auto &item)
            {
                return item.first == locale;
            });

            if(entry == ranges::end(SDK_LANGUAGE_DATA))
            {
                REQUIRE_LANGUAGE_VALUE(!required, error_key_t::language_pack_unavailable, name);
                return nullopt;
            }

            document = nlohmann::json::parse(entry->second, nullptr, false);
        }
        else
        {
            auto path = directory / name;

            if(!required && !filesystem::is_regular_file(path))
            {
                return nullopt;
            }

            name = convert_u32str_to_str(path.u32string());
            ifstream stream(path, ios::binary);
            REQUIRE_LANGUAGE_VALUE(stream.good(), error_key_t::language_pack_unavailable, name);
            document = nlohmann::json::parse(stream, nullptr, false);
        }

        REQUIRE_LANGUAGE_VALUE(document.is_object(), error_key_t::language_pack_object_required, name);
        unordered_map<u32string, u32string> result;

        for(const auto &[key, value] : document.items())
        {
            REQUIRE_LANGUAGE_VALUE(value.is_string(), error_key_t::language_value_text_required, key);
            result.emplace(convert_str_to_u32str(key), convert_str_to_u32str(value.get<string>()));
        }

        return result;
    }

    language_pack::language_pack() : language_pack(filesystem::path{})
    {
    }

    language_pack::language_pack(filesystem::path directory) : directory(move(directory))
    {
        select_language(convert_str_to_u32str(get_preferred_ui_language()));
    }

    language_pack &language_pack::get_current()
    {
        static language_pack language;
        return language;
    }

    unique_ptr<language_pack> language_pack::load_directory(const filesystem::path &path)
    {
        return unique_ptr<language_pack>(new language_pack(filesystem::absolute(path)));
    }

    void language_pack::select_language(const u32string &language)
    {
        auto code = get_language_code(language);
        auto next = move(*load_language(ENGLISH_LANGUAGE, true));
        auto localized = (code == ENGLISH_LANGUAGE) ? nullopt : load_language(code, false);

        if(localized)
        {
            for(auto &[key, value] : *localized)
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

    vector<u32string> language_pack::get_available_locale_list() const
    {
        vector<u32string> result;

        if(directory.empty())
        {
            for(const auto &[code, document] : SDK_LANGUAGE_DATA)
            {
                result.push_back(convert_str_to_u32str(string(code)));
            }

            return result;
        }

        for(const auto &entry : filesystem::directory_iterator(directory))
        {
            if(entry.is_regular_file() && (entry.path().extension() == LANGUAGE_FILE_EXTENSION))
            {
                auto code = entry.path().stem().u32string();

                if(code == get_language_code(code))
                {
                    result.push_back(move(code));
                }
            }
        }

        ranges::sort(result);
        return result;
    }

    vector<u32string> language_pack::get_key_list() const
    {
        lock_guard lock(gate);
        vector<u32string> result;
        result.reserve(value_map.size());

        for(const auto &entry : value_map)
        {
            result.push_back(entry.first);
        }

        ranges::sort(result);
        return result;
    }

    size_t language_pack::get_size() const
    {
        lock_guard lock(gate);
        return value_map.size();
    }

    optional<u32string> language_pack::find_text(const u32string &key) const
    {
        lock_guard lock(gate);
        auto found = value_map.find(key);
        return (found == value_map.end()) ? nullopt : optional<u32string>{found->second};
    }

    u32string language_pack::get_text(const u32string &key) const
    {
        return find_text(key).value_or(key);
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