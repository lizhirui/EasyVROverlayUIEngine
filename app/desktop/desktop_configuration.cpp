#include "desktop_configuration.h"
#include <json.hpp>
#include "application_support.h"
#include "driver/application_environment.h"
#include <easyvrui.h>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <sstream>
#include <system_error>
#include <thread>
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
    auto reason = desktop_text_key_t::application_rejected;
    return get_application_id(path, &reason) ? optional<desktop_text_key_t>{} : optional{reason};
}

optional<u32string> desktop_configuration::get_application_id(const filesystem::path &path, desktop_text_key_t *failure)
{
    auto reject = [failure](desktop_text_key_t reason) -> optional<u32string>
    {
        if(failure)
        {
            *failure = reason;
        }

        return {};
    };

    error_code error;

    if(!filesystem::is_regular_file(path, error))
    {
        return reject(desktop_text_key_t::manifest_unavailable);
    }

    try
    {
        auto entry = easyvrui::read_application_entry(path);

        if(entry.type != easyvrui::application_type_t::application)
        {
            return reject(desktop_text_key_t::manifest_invalid);
        }

        const auto &target = (entry.runtime == easyvrui::application_runtime_t::python) ? entry.script : entry.executable;

        if(!filesystem::is_regular_file(target, error))
        {
            return reject(desktop_text_key_t::manifest_launch_missing);
        }

        auto id = move(entry.id);

        ranges::transform(id, id.begin(), [](char32_t value)
        {
            return ((value >= U'A') && (value <= U'Z')) ? static_cast<char32_t>(value + (U'a' - U'A')) : value;
        });

        return ((id == U"desktop") || (id == U"easyvrui_desktop")) ? reject(desktop_text_key_t::application_rejected) : optional{move(id)};
    }
    catch(const exception &)
    {
        return reject(ifstream(path, ios::binary) ? desktop_text_key_t::manifest_invalid : desktop_text_key_t::manifest_unavailable);
    }
}

optional<u32string> desktop_configuration::get_application_id(const filesystem::path &path)
{
    return get_application_id(path, nullptr);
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

    ostringstream output;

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

    random_device random;
    auto staging_directory = directory / (".desktop-" + to_string(random()));
    DESKTOP_REQUIRE(filesystem::create_directory(staging_directory), easyvrui::error_key_t::operation_failed);
    auto staging_path = staging_directory / user_path.filename();

    try
    {
        ofstream staging(staging_path, ios::binary);
        staging.exceptions(ios::badbit | ios::failbit);
        staging << output.str();
        staging.flush();
        staging.close();
        static constexpr size_t PUBLISH_ATTEMPT_COUNT = 4u;
        static constexpr chrono::milliseconds PUBLISH_RETRY_DELAY{40};
        error_code error;

        for(size_t attempt = 0u;attempt < PUBLISH_ATTEMPT_COUNT;attempt++)
        {
            filesystem::rename(staging_path, user_path, error);

            if(((error != errc::permission_denied) && (error != errc::device_or_resource_busy)) || ((attempt + 1u) == PUBLISH_ATTEMPT_COUNT))
            {
                break;
            }

            this_thread::sleep_for(PUBLISH_RETRY_DELAY);
        }

        DESKTOP_REQUIRE(!error, easyvrui::error_key_t::operation_failed, desktop_support::convert_u32str_to_str(user_path.u32string()));
    }
    catch(...)
    {
        error_code ignored;
        filesystem::remove(staging_path, ignored);
        filesystem::remove(staging_directory, ignored);
        throw;
    }

    error_code ignored;
    filesystem::remove(staging_directory, ignored);
}

desktop_configuration::desktop_configuration(const filesystem::path &user, const filesystem::path &system, bool load_on_start) : user_path(get_user_path(user)), system_path(system.empty() ? (easyvrui::get_application_directory() / "config.json") : filesystem::absolute(system).lexically_normal())
{
    if(!filesystem::exists(user_path))
    {
        write_user_manifest_path_list({});
    }

    if(load_on_start)
    {
        reload();
    }
}

const vector<filesystem::path> &desktop_configuration::get_manifest_path_list() const
{
    return manifest_path_list;
}

u32string desktop_configuration::take_user_load_error()
{
    return exchange(user_load_error, {});
}

bool desktop_configuration::is_user_manifest(const filesystem::path &path) const
{
    return user_manifest_path_set.contains(path);
}

bool desktop_configuration::add_user_manifest(const filesystem::path &path, desktop_text_key_t *failure)
{
    error_code error;
    auto target = filesystem::absolute(path, error).lexically_normal();
    auto reason = desktop_text_key_t::manifest_unavailable;
    auto id = error ? optional<u32string>{} : get_application_id(target, &reason);

    if(!id)
    {
        if(failure)
        {
            *failure = reason;
        }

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
        vector<filesystem::path> path_list;

        try
        {
            path_list = read_manifest_path_list(*path);
        }
        catch(const exception &error)
        {
            if(path != &user_path)
            {
                throw;
            }

            user_load_error = (user_path.u32string() + U"\n") + easyvrui::get_user_error_message(error);
        }

        for(auto &manifest : path_list)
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