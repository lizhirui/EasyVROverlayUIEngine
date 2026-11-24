#include "desktop_configuration.h"
#include <json.hpp>
#include "application_support.h"
#include "driver/application_environment.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace std;

filesystem::path desktop_configuration::get_user_path(const filesystem::path &path)
{
    if(!path.empty())
    {
        return filesystem::absolute(path).lexically_normal();
    }

    auto profile = application_environment::get_user_directory();
    DESKTOP_REQUIRE(!profile.empty(), easyvrui::error_key_t::operation_failed);
    filesystem::path directory = (filesystem::absolute(profile) / "easyvrui") / "desktop";
    filesystem::create_directories(directory);
    return directory / "config.json";
}

optional<desktop_text_key_t> desktop_configuration::get_manifest_error(const filesystem::path &path)
{
    error_code error;

    if(!filesystem::is_regular_file(path, error))
    {
        return desktop_text_key_t::manifest_unavailable;
    }

    auto extension = path.extension().wstring();

    ranges::transform(extension, extension.begin(), [](wchar_t value)
    {
        return static_cast<wchar_t>(towlower(value));
    });

    if(extension != L".easyvrui")
    {
        return desktop_text_key_t::manifest_invalid;
    }

    ifstream source(path, ios::binary);

    if(!source)
    {
        return desktop_text_key_t::manifest_unavailable;
    }

    auto manifest = nlohmann::json::parse(source, nullptr, false);

    auto is_text = [](const nlohmann::json &item, bool allow_empty = false)
    {
        if(!item.is_string())
        {
            return false;
        }

        const auto &text = item.get_ref<const string &>();
        return (allow_empty || !text.empty()) && (text.find('\0') == string::npos);
    };

    if((!manifest.is_object() || !manifest.contains("name")) || !manifest.contains("launch"))
    {
        return desktop_text_key_t::manifest_invalid;
    }

    static constexpr string_view MANIFEST_FIELD_LIST[]{"id", "name", "type", "launch", "icon"};

    for(const auto &field : manifest.items())
    {
        if(ranges::find(MANIFEST_FIELD_LIST, string_view(field.key())) == ranges::end(MANIFEST_FIELD_LIST))
        {
            return desktop_text_key_t::manifest_invalid;
        }
    }

    const auto &name = manifest.at("name");
    const auto &launch = manifest.at("launch");

    if((!name.is_object() || !launch.is_object()) || !launch.contains("runtime"))
    {
        return desktop_text_key_t::manifest_invalid;
    }

    if((manifest.contains("id") && !is_text(manifest.at("id"))) || (manifest.contains("type") && (manifest.at("type") != "application")))
    {
        return desktop_text_key_t::manifest_invalid;
    }

    set<string> locale_set;

    for(const auto &entry : name.items())
    {
        string locale = entry.key();

        ranges::transform(locale, locale.begin(), [](char character)
        {
            if(character == '_')
            {
                return '-';
            }

            return ((character >= 'A') && (character <= 'Z')) ? static_cast<char>(character + ('a' - 'A')) : character;
        });

        if(((locale.empty() || locale.starts_with('-')) || (locale.ends_with('-') || (locale.find("--") != string::npos))) || (!is_text(entry.value()) || !locale_set.insert(locale).second))
        {
            return desktop_text_key_t::manifest_invalid;
        }

        if(locale.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != string::npos)
        {
            return desktop_text_key_t::manifest_invalid;
        }
    }

    const auto &runtime = launch.at("runtime");

    if(!locale_set.contains("en") || ((runtime != "native") && (runtime != "python")))
    {
        return desktop_text_key_t::manifest_invalid;
    }

    const auto *target_field = (runtime == "python") ? "script" : "executable";

    if(!launch.contains(target_field) || !is_text(launch.at(target_field)))
    {
        return desktop_text_key_t::manifest_invalid;
    }

    for(const auto &field : launch.items())
    {
        if(((field.key() != "runtime") && (field.key() != target_field)) && ((field.key() != "argument_list") && (field.key() != "run_as_administrator")))
        {
            return desktop_text_key_t::manifest_invalid;
        }
    }

    if(launch.contains("run_as_administrator") && !launch.at("run_as_administrator").is_boolean())
    {
        return desktop_text_key_t::manifest_invalid;
    }

    if(launch.contains("argument_list"))
    {
        const auto &argument_list = launch.at("argument_list");

        if(!argument_list.is_array() || ranges::any_of(argument_list, [&is_text](const auto &argument)
        {
            return !is_text(argument, true);

        }))
        {
            return desktop_text_key_t::manifest_invalid;
        }
    }

    if(manifest.contains("icon"))
    {
        const auto &icon = manifest.at("icon");

        if(!icon.is_object() || (icon.size() != 1u))
        {
            return desktop_text_key_t::manifest_invalid;
        }

        if(icon.contains("path"))
        {
            if(!is_text(icon.at("path")))
            {
                return desktop_text_key_t::manifest_invalid;
            }
        }
        else
        {
            if(!icon.contains("base64") || !is_text(icon.at("base64")))
            {
                return desktop_text_key_t::manifest_invalid;
            }

            string_view data = icon.at("base64").get_ref<const string &>();
            static constexpr string_view ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            size_t last = min(data.find('='), data.size());
            size_t padding = data.size() - last;

            if(((data.size() % size_t{4u}) != 0u) || ((padding > 2u) || (data.substr(0u, last).find_first_not_of(ALPHABET) != string::npos)))
            {
                return desktop_text_key_t::manifest_invalid;
            }

            if(padding != 0u)
            {
                size_t permitted_bits = (padding == 1u) ? size_t{2u} : size_t{4u};

                if((data.find_first_not_of('=', last) != string::npos) || ((ALPHABET.find(data[last - size_t{1u}]) & ((size_t{1u} << permitted_bits) - size_t{1u})) != 0u))
                {
                    return desktop_text_key_t::manifest_invalid;
                }
            }
        }
    }

    const auto &text = launch.at(target_field).get_ref<const string &>();
    filesystem::path target(u8string(reinterpret_cast<const char8_t *>(text.data()), text.size()));

    if(!filesystem::is_regular_file(path.parent_path() / target, error))
    {
        return desktop_text_key_t::manifest_launch_missing;
    }

    return {};
}

optional<u32string> desktop_configuration::get_application_id(const filesystem::path &path)
{
    if(get_manifest_error(path))
    {
        return {};
    }

    u32string id = easyvrui::read_application_entry(path).id;

    ranges::transform(id, id.begin(), [](char32_t value)
    {
        return ((value >= U'A') && (value <= U'Z')) ? static_cast<char32_t>(value + (U'a' - U'A')) : value;
    });

    return ((id == U"desktop") || (id == U"easyvrui_desktop")) ? optional<u32string>{} : optional<u32string>{move(id)};
}

bool desktop_configuration::matches_manifest(const filesystem::path &manifest, const filesystem::path &target, const optional<u32string> &id)
{
    error_code error;
    return ((manifest == target) || filesystem::equivalent(manifest, target, error)) || (id && (get_application_id(manifest) == id));
}

vector<filesystem::path> desktop_configuration::read_manifest_path_list(const filesystem::path &path)
{
    if(!filesystem::exists(path))
    {
        return {};
    }

    ifstream input(path, ios::binary);
    DESKTOP_REQUIRE(static_cast<bool>(input), easyvrui::error_key_t::operation_failed, desktop_support::convert_u32str_to_str(path.u32string()));
    auto document = nlohmann::json::parse(input);
    DESKTOP_REQUIRE(document.is_object(), easyvrui::error_key_t::property_type_mismatch);
    auto entry = document.find("application_list");

    if(entry == document.end())
    {
        return {};
    }

    DESKTOP_REQUIRE(entry->is_array(), easyvrui::error_key_t::property_type_mismatch);
    vector<filesystem::path> result;

    for(const auto &value : *entry)
    {
        if(!value.is_string() || value.get_ref<const string &>().empty())
        {
            continue;
        }

        filesystem::path manifest(desktop_support::convert_str_to_u32str(value.get_ref<const string &>()));
        result.push_back((manifest.is_relative() ? (path.parent_path() / manifest) : manifest).lexically_normal());
    }

    return result;
}

void desktop_configuration::write_user_manifest_path_list(const vector<filesystem::path> &path_list) const
{
    filesystem::path directory = user_path.parent_path();
    vector<string> text_list;

    for(const filesystem::path &manifest : path_list)
    {
        filesystem::path relative = manifest.lexically_relative(directory);
        filesystem::path configured = relative.empty() ? manifest : relative;
        text_list.push_back(desktop_support::convert_u32str_to_str(configured.u32string()));
    }

    ofstream output(user_path, ios::binary | ios::trunc);
    DESKTOP_REQUIRE(static_cast<bool>(output), easyvrui::error_key_t::operation_failed, desktop_support::convert_u32str_to_str(user_path.u32string()));

    if(text_list.empty())
    {
        output << "{\n    \"application_list\": []\n}";
    }
    else
    {
        output << "{\n    \"application_list\":\n    [\n";

        for(size_t index = 0u;index < text_list.size();index++)
        {
            (output << "        ") << nlohmann::json(text_list[index]).dump();
            output << (((index + 1u) == text_list.size()) ? "\n" : ",\n");
        }

        output << "    ]\n}";
    }

    DESKTOP_REQUIRE(static_cast<bool>(output), easyvrui::error_key_t::operation_failed, desktop_support::convert_u32str_to_str(user_path.u32string()));
}

desktop_configuration::desktop_configuration(const filesystem::path &user, const filesystem::path &system) : user_path(get_user_path(user)), system_path(system.empty() ? (easyvrui::get_application_directory() / "config.json") : filesystem::absolute(system).lexically_normal())
{
    if(!filesystem::exists(user_path))
    {
        write_user_manifest_path_list({});
    }

    reload();
}

const vector<filesystem::path> &desktop_configuration::get_manifest_path_list() const
{
    return manifest_path_list;
}

bool desktop_configuration::is_user_manifest(const filesystem::path &path) const
{
    return user_manifest_path_set.contains(path);
}

bool desktop_configuration::add_user_manifest(const filesystem::path &path, desktop_text_key_t *failure)
{
    error_code error;
    auto target = filesystem::absolute(path, error).lexically_normal();
    auto reason = error ? optional{desktop_text_key_t::manifest_unavailable} : get_manifest_error(target);

    if(reason)
    {
        if(failure)
        {
            *failure = *reason;
        }

        return false;
    }

    auto id = get_application_id(target);

    if(!id)
    {
        return false;
    }

    reload();

    if(ranges::any_of(manifest_path_list, [&id](const auto &manifest)
    {
        return get_application_id(manifest) == id;

    }))
    {
        if(failure)
        {
            *failure = desktop_text_key_t::manifest_already_added;
        }

        return false;
    }

    auto list = read_manifest_path_list(user_path);
    list.push_back(move(target));
    write_user_manifest_path_list(list);
    reload();
    return true;
}

bool desktop_configuration::remove_user_manifest(const filesystem::path &path)
{
    auto target = filesystem::absolute(path).lexically_normal();
    auto id = get_application_id(target);

    auto matches_target = [&target, &id](const auto &manifest)
    {
        return matches_manifest(manifest, target, id);
    };

    if(matches_manifest(user_path, system_path, nullopt) || ranges::any_of(read_manifest_path_list(system_path), matches_target))
    {
        return false;
    }

    auto list = read_manifest_path_list(user_path);
    auto count = erase_if(list, matches_target);

    if(count == 0u)
    {
        return false;
    }

    write_user_manifest_path_list(list);
    reload();
    return true;
}

void desktop_configuration::reload()
{
    set<u32string> id_set;
    vector<filesystem::path> result;
    set<filesystem::path> user_result;

    for(const auto *path : {&system_path, &user_path})
    {
        for(auto &manifest : read_manifest_path_list(*path))
        {
            auto id = get_application_id(manifest);

            if(id && id_set.insert(move(*id)).second)
            {
                if(path == &user_path)
                {
                    user_result.insert(manifest);
                }

                result.push_back(move(manifest));
            }
        }
    }

    manifest_path_list = move(result);
    user_manifest_path_set = move(user_result);
}