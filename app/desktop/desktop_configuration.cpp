#include "desktop_configuration.h"
#include <json.hpp>
#include "application_support.h"
#include "driver/application_environment.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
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

    try
    {
        auto entry = easyvrui::read_application_entry(path);

        if(entry.type != easyvrui::application_type_t::application)
        {
            return desktop_text_key_t::manifest_invalid;
        }

        const auto &target = (entry.runtime == easyvrui::application_runtime_t::python) ? entry.script : entry.executable;
        return filesystem::is_regular_file(target, error) ? optional<desktop_text_key_t>{} : desktop_text_key_t::manifest_launch_missing;
    }
    catch(const exception &)
    {
        return ifstream(path, ios::binary) ? desktop_text_key_t::manifest_invalid : desktop_text_key_t::manifest_unavailable;
    }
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