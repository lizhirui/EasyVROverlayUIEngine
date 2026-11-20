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

optional<u32string> desktop_configuration::get_application_id(const filesystem::path &path)
{
    try
    {
        const auto ENTRY = easyvrui::read_application_entry(path);
        const auto &LAUNCH_PATH = (ENTRY.runtime == easyvrui::application_runtime_t::python) ? ENTRY.script : ENTRY.executable;

        if((ENTRY.category != easyvrui::application_category_t::application) || !filesystem::is_regular_file(LAUNCH_PATH))
        {
            return nullopt;
        }

        u32string id = ENTRY.id;

        transform(id.begin(), id.end(), id.begin(), [](char32_t value)
        {
            return ((value >= U'A') && (value <= U'Z')) ? static_cast<char32_t>(value + (U'a' - U'A')) : value;
        });

        if((id == U"desktop") || (id == U"easyvrui_desktop"))
        {
            return nullopt;
        }

        return id;
    }
    catch(const exception &)
    {
        return nullopt;
    }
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

bool desktop_configuration::add_user_manifest(const filesystem::path &path)
{
    auto target = filesystem::absolute(path).lexically_normal();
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
    auto list = read_manifest_path_list(user_path);

    auto count = erase_if(list, [&target](const auto &manifest)
    {
        error_code error;
        return (manifest == target) || filesystem::equivalent(manifest, target, error);
    });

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

    for(const auto &path : {system_path, user_path})
    {
        for(auto &manifest : read_manifest_path_list(path))
        {
            auto id = get_application_id(manifest);

            if(id && id_set.insert(move(*id)).second)
            {
                result.push_back(move(manifest));
            }
        }
    }

    manifest_path_list = move(result);
}