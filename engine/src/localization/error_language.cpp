#include "error_language.h"
#include "common/text_encoding.h"
#include <cstddef>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

using namespace std;

error_language::error_language(filesystem::path directory, const u32string &language) : translation_pack(move(directory), language)
{
}

string error_language::get_text(const exception &error, const source_location &location) const
{
    auto engine = dynamic_cast<const engine_error *>(&error);

    if(engine == nullptr)
    {
        return get_error_message(error, location);
    }

    string key(get_language_key(engine->get_key()));
    const u32string *translated = translation_pack.find(convert_str_to_u32str(key));

    if(translated == nullptr)
    {
        return engine->get_message(key);
    }

    vector<u32string> argument_list;
    argument_list.reserve(engine->get_argument_list().size());

    for(const string &argument : engine->get_argument_list())
    {
        argument_list.push_back(convert_str_to_u32str(argument));
    }

    return engine->get_message(key, convert_u32str_to_str(format_text(*translated, argument_list)));
}

void error_language::select(const u32string &language)
{
    translation_pack.select(language);
}

void initialize_error_language(const filesystem::path &directory, const u32string &language)
{
    auto next = make_unique<error_language>(directory, language);
    lock_guard lock(error_language::error_language_mutex);
    error_language::active_error_language = move(next);
}

void select_error_language(const u32string &language)
{
    lock_guard lock(error_language::error_language_mutex);

    if(error_language::active_error_language)
    {
        error_language::active_error_language->select(language);
    }
}

string get_localized_error_message(const exception &error, const source_location &location)
{
    lock_guard lock(error_language::error_language_mutex);

    if(error_language::active_error_language)
    {
        return error_language::active_error_language->get_text(error, location);
    }

    return get_error_message(error, location);
}