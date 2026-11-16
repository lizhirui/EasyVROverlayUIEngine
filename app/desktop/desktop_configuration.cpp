#include "desktop_configuration.h"
#include "driver/application_environment.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

filesystem::path desktop_configuration::get_configuration_path(const filesystem::path &path) const
{
    if(!path.empty())
    {
        return filesystem::absolute(path).lexically_normal();
    }

    auto profile = application_environment::get_user_directory();
    easyvrui::REQUIRE(!profile.empty(), easyvrui::error_key_t::operation_failed);
    filesystem::path directory = (filesystem::absolute(profile) / "easyvrui") / "desktop";
    filesystem::create_directories(directory);
    return directory / "config.json";
}

bool desktop_configuration::is_excluded_manifest(const filesystem::path &path) const
{
    auto lowercase = [](u32string text)
    {
        transform(text.begin(), text.end(), text.begin(), [](char32_t value)
        {
            return ((value >= U'A') && (value <= U'Z')) ? static_cast<char32_t>((value - U'A') + U'a') : value;
        });

        return text;
    };

    u32string id = lowercase(path.stem().u32string());

    try
    {
        auto entry = easyvrui::read_application_entry(path);

        if(entry.category != easyvrui::application_category_t::application)
        {
            return true;
        }

        id = lowercase(entry.id);
    }
    catch(const exception &)
    {
    }

    return ((id == U"desktop") || (id == U"easyvrui_desktop")) || (((id == U"standard_104") || (id == U"easyvrui_english")) || ((id == U"easyvrui_pinyin") || (id == U"easyvrui_japanese")));
}

filesystem::path desktop_configuration::find_default_manifest(const filesystem::path &directory, const filesystem::path &name) const
{
    filesystem::path adjacent = directory / (name.wstring() + L".easyvrui");

    if(filesystem::is_regular_file(adjacent))
    {
        return adjacent;
    }

    return {};
}

void desktop_configuration::write_manifest_path_list(const vector<filesystem::path> &path_list) const
{
    filesystem::path directory = configuration_path.parent_path();
    vector<string> text_list;

    for(const filesystem::path &manifest : path_list)
    {
        filesystem::path relative = manifest.lexically_relative(directory);
        filesystem::path configured = relative.empty() ? manifest : relative;
        text_list.push_back(easyvrui::convert_u32str_to_str(configured.u32string()));
    }

    ofstream output(configuration_path, ios::binary | ios::trunc);
    easyvrui::REQUIRE(static_cast<bool>(output), easyvrui::error_key_t::operation_failed, easyvrui::convert_u32str_to_str(configuration_path.u32string()));

    if(text_list.empty())
    {
        output << "{\n    \"application_list\": []\n}\n";
    }
    else
    {
        output << "{\n    \"application_list\":\n    [\n";

        for(size_t index = 0u;index < text_list.size();index++)
        {
            (output << "        ") << easyvrui::json(text_list[index]).dump();
            output << (((index + 1u) == text_list.size()) ? "\n" : ",\n");
        }

        output << "    ]\n}\n";
    }

    easyvrui::REQUIRE(static_cast<bool>(output), easyvrui::error_key_t::operation_failed, easyvrui::convert_u32str_to_str(configuration_path.u32string()));
}

void desktop_configuration::create_default_file()
{
    filesystem::path directory = easyvrui::get_application_directory();
    vector<filesystem::path> path_list;

    for(const filesystem::path &name : {filesystem::path("task_manager"), filesystem::path("file_manager"), filesystem::path("demo"), filesystem::path("demo_python"), filesystem::path("form_designer")})
    {
        filesystem::path manifest = find_default_manifest(directory, name);

        if(!manifest.empty())
        {
            path_list.push_back(manifest);
        }
    }

    write_manifest_path_list(path_list);
}

desktop_configuration::desktop_configuration(const filesystem::path &path) : configuration_path(get_configuration_path(path))
{
    reload();
}

const vector<filesystem::path> &desktop_configuration::get_manifest_path_list() const
{
    return manifest_path_list;
}

void desktop_configuration::reload()
{
    if(!filesystem::exists(configuration_path))
    {
        create_default_file();
    }

    ifstream input(configuration_path, ios::binary);
    easyvrui::REQUIRE(static_cast<bool>(input), easyvrui::error_key_t::operation_failed, easyvrui::convert_u32str_to_str(configuration_path.u32string()));
    easyvrui::json document = easyvrui::json::parse(input);
    easyvrui::REQUIRE((document.is_object() && document.contains("application_list")) && document.at("application_list").is_array(), easyvrui::error_key_t::property_type_mismatch, string("application_list@") + easyvrui::convert_u32str_to_str(configuration_path.u32string()));
    vector<filesystem::path> loaded;
    set<filesystem::path> unique_path_set;
    bool changed = false;

    for(const auto &value : document.at("application_list"))
    {
        easyvrui::REQUIRE(value.is_string(), easyvrui::error_key_t::property_type_mismatch, string("application_list@") + easyvrui::convert_u32str_to_str(configuration_path.u32string()));
        auto text = easyvrui::convert_str_to_u32str(value.get<string>());
        filesystem::path manifest(easyvrui::convert_u32str_to_wstr(text));
        easyvrui::REQUIRE(!manifest.empty(), easyvrui::error_key_t::property_type_mismatch, string("application_list@") + easyvrui::convert_u32str_to_str(configuration_path.u32string()));

        if(manifest.is_relative())
        {
            manifest = configuration_path.parent_path() / manifest;
        }

        manifest = manifest.lexically_normal();

        if(is_excluded_manifest(manifest))
        {
            changed = true;
            continue;
        }

        if(unique_path_set.insert(manifest).second)
        {
            loaded.push_back(manifest);
        }
        else
        {
            changed = true;
        }
    }

    filesystem::path catalog_path = easyvrui::get_application_directory() / "application_catalog.json";

    if(filesystem::is_regular_file(catalog_path))
    {
        ifstream catalog_input(catalog_path, ios::binary);
        easyvrui::REQUIRE(static_cast<bool>(catalog_input), easyvrui::error_key_t::operation_failed);
        easyvrui::json catalog = easyvrui::json::parse(catalog_input);
        easyvrui::REQUIRE((catalog.is_object() && catalog.contains("application_list")) && catalog.at("application_list").is_array(), easyvrui::error_key_t::property_type_mismatch);

        for(const auto &value : catalog.at("application_list"))
        {
            easyvrui::REQUIRE(value.is_string(), easyvrui::error_key_t::property_type_mismatch);
            filesystem::path manifest(easyvrui::convert_str_to_u32str(value.get<string>()));

            if(manifest.is_relative())
            {
                manifest = catalog_path.parent_path() / manifest;
            }

            manifest = manifest.lexically_normal();

            if(is_excluded_manifest(manifest))
            {
                continue;
            }

            try
            {
                easyvrui::read_application_entry(manifest);
            }
            catch(const exception &)
            {
                continue;
            }

            if(unique_path_set.insert(manifest).second)
            {
                loaded.push_back(manifest);
                changed = true;
            }
        }
    }

    vector<filesystem::path> discovered;
    error_code scan_error;

    for(filesystem::directory_iterator iterator(easyvrui::get_application_directory(), scan_error), end;(!scan_error) && (iterator != end);iterator.increment(scan_error))
    {
        const filesystem::path &manifest = iterator->path();
        error_code file_error;
        wstring extension = manifest.extension().wstring();

        transform(extension.begin(), extension.end(), extension.begin(), [](wchar_t value)
        {
            return static_cast<wchar_t>(towlower(value));
        });

        if((extension != L".easyvrui") || !iterator->is_regular_file(file_error))
        {
            continue;
        }

        discovered.push_back(manifest);
    }

    sort(discovered.begin(), discovered.end());

    for(const filesystem::path &manifest : discovered)
    {
        if(is_excluded_manifest(manifest))
        {
            continue;
        }

        try
        {
            easyvrui::read_application_entry(manifest);
        }
        catch(const exception &)
        {
            continue;
        }

        filesystem::path normalized = manifest.lexically_normal();

        if(unique_path_set.insert(normalized).second)
        {
            loaded.push_back(normalized);
            changed = true;
        }
    }

    if(changed)
    {
        write_manifest_path_list(loaded);
    }

    manifest_path_list = move(loaded);
}