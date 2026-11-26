#include "screen_configuration.h"
#include "application_support.h"
#include "driver/configuration_lock.h"
#include <json.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

using namespace std;

bool screen_configuration::is_finite_pose(const screen_monitor_setting_t &setting)
{
    auto is_finite_vector = [](const easyvrui::vec3_t &value)
    {
        return (isfinite(value.x) && isfinite(value.y)) && isfinite(value.z);
    };

    bool valid_scale = isfinite(setting.physical_scale) && (setting.physical_scale > 0.0);
    return ((is_finite_vector(setting.position) && is_finite_vector(setting.rotation)) && valid_scale) && (isfinite(setting.curvature) && (setting.curvature >= 0.0));
}

void screen_configuration::write_configuration_json(ostream &output, const string &formatted)
{
    istringstream input(formatted);
    string line;

    while(getline(input, line))
    {
        if(line.ends_with(": {") || line.ends_with(": ["))
        {
            size_t indent = line.find_first_not_of(' ');
            ((((output << line.substr(0u, line.size() - size_t{2u})) << '\n') << string(indent, ' ')) << line.back()) << '\n';
        }
        else
        {
            (output << line) << '\n';
        }
    }
}

filesystem::path screen_configuration::get_default_path()
{
    auto directory = screen_support::get_local_app_data_directory();
    return directory.is_absolute() ? (((directory / "easyvrui") / "easyvrscreen") / "config.json") : filesystem::path{};
}

screen_configuration::screen_configuration(const filesystem::path &path) : config_path(path.empty() ? get_default_path() : filesystem::absolute(path))
{
}

bool screen_configuration::load()
{
    if(config_path.empty())
    {
        return false;
    }

    invalid_monitor_key_list.clear();

    try
    {
        ifstream input(config_path, ios::binary);

        if(!input)
        {
            return false;
        }

        auto value = nlohmann::json::parse(input);
        const auto &setting_map = value.at("monitor_map");

        if(!setting_map.is_object())
        {
            return false;
        }

        map<u32string, screen_monitor_setting_t> loaded_map;

        auto read_vector = [](const nlohmann::json &record)
        {
            return easyvrui::vec3_t{record.at("x").get<double>(), record.at("y").get<double>(), record.at("z").get<double>()};
        };

        for(const auto &[key, entry] : setting_map.items())
        {
            try
            {
                screen_monitor_setting_t setting;
                setting.has_pose = entry.at("has_pose").get<bool>();

                if(setting.has_pose)
                {
                    setting.position = read_vector(entry.at("position"));
                    setting.rotation = read_vector(entry.at("rotation"));
                    setting.physical_scale = entry.at("physical_scale").get<double>();
                    setting.curvature = entry.at("curvature").get<double>();

                    if(!is_finite_pose(setting))
                    {
                        invalid_monitor_key_list.push_back(screen_support::convert_str_to_u32str(key));
                        continue;
                    }
                }

                loaded_map.emplace(screen_support::convert_str_to_u32str(key), setting);
            }
            catch(const exception &)
            {
                invalid_monitor_key_list.push_back(screen_support::convert_str_to_u32str(key));
            }
        }

        bool loaded_pin = value.value("toolbar_pinned", false);
        screen_input_setting_t loaded_input;
        loaded_input.accept_pointer = value.value("accept_pointer", loaded_input.accept_pointer);
        loaded_input.accept_keyboard = value.value("accept_keyboard", loaded_input.accept_keyboard);
        loaded_input.enable_virtual_keyboard = value.value("enable_virtual_keyboard", loaded_input.enable_virtual_keyboard);
        loaded_input.enable_ime = value.value("enable_ime", loaded_input.enable_ime);
        monitor_map.swap(loaded_map);
        toolbar_pinned = loaded_pin;
        input_setting = loaded_input;
        saved_toolbar_pinned = loaded_pin;
        saved_input_setting = loaded_input;
        changed_monitor_set.clear();
        return true;
    }
    catch(const exception &)
    {
        return false;
    }
}

const vector<u32string> &screen_configuration::get_invalid_monitor_key_list() const
{
    return invalid_monitor_key_list;
}

bool screen_configuration::save()
{
    if(config_path.empty())
    {
        return false;
    }

    try
    {
        filesystem::create_directories(config_path.parent_path());
        configuration_lock lock(config_path);
        screen_configuration latest(config_path);
        latest.load();

        for(const auto &key : changed_monitor_set)
        {
            latest.monitor_map.insert_or_assign(key, monitor_map.at(key));
        }

        if(toolbar_pinned != saved_toolbar_pinned)
        {
            latest.toolbar_pinned = toolbar_pinned;
        }

        for(auto field : {&screen_input_setting_t::accept_pointer, &screen_input_setting_t::accept_keyboard, &screen_input_setting_t::enable_virtual_keyboard, &screen_input_setting_t::enable_ime})
        {
            if((input_setting.*field) != (saved_input_setting.*field))
            {
                latest.input_setting.*field = input_setting.*field;
            }
        }

        if(!latest.write_configuration())
        {
            return false;
        }

        changed_monitor_set.clear();
        saved_toolbar_pinned = toolbar_pinned;
        saved_input_setting = input_setting;
        return true;
    }
    catch(const exception &)
    {
        return false;
    }
}

bool screen_configuration::write_configuration() const
{
    if(config_path.empty())
    {
        return false;
    }

    filesystem::path staging_directory;
    filesystem::path staging_path;

    try
    {
        constexpr int32_t JSON_INDENT_WIDTH = 4;
        auto setting_map = nlohmann::json::object();

        auto write_vector = [](const easyvrui::vec3_t &vector)
        {
            return nlohmann::json{{"x", vector.x}, {"y", vector.y}, {"z", vector.z}};
        };

        for(const auto &[key, setting] : monitor_map)
        {
            nlohmann::json entry{{"has_pose", setting.has_pose}};

            if(setting.has_pose)
            {
                if(!is_finite_pose(setting))
                {
                    return false;
                }

                entry["position"] = write_vector(setting.position);
                entry["rotation"] = write_vector(setting.rotation);
                entry["physical_scale"] = setting.physical_scale;
                entry["curvature"] = setting.curvature;
            }

            setting_map.emplace(screen_support::convert_u32str_to_str(key), move(entry));
        }

        auto parent = config_path.parent_path();
        filesystem::create_directories(parent);
        random_device random;
        auto candidate = parent / (".easyvrscreen-" + to_string(random()));

        if(!filesystem::create_directory(candidate))
        {
            return false;
        }

        staging_directory.swap(candidate);
        staging_path = staging_directory / "config.json";
        ofstream output(staging_path, ios::binary | ios::trunc);
        output.exceptions(ios::badbit | ios::failbit);
        write_configuration_json(output, nlohmann::json{{"monitor_map", move(setting_map)}, {"toolbar_pinned", toolbar_pinned}, {"accept_pointer", input_setting.accept_pointer}, {"accept_keyboard", input_setting.accept_keyboard}, {"enable_virtual_keyboard", input_setting.enable_virtual_keyboard}, {"enable_ime", input_setting.enable_ime}}.dump(JSON_INDENT_WIDTH));
        output.close();
        filesystem::rename(staging_path, config_path);
    }
    catch(const exception &)
    {
        error_code ignored;

        if(!staging_path.empty())
        {
            filesystem::remove(staging_path, ignored);
        }

        if(!staging_directory.empty())
        {
            filesystem::remove(staging_directory, ignored);
        }

        return false;
    }

    error_code ignored;
    filesystem::remove(staging_directory, ignored);
    return true;
}

bool screen_configuration::get_toolbar_pinned() const
{
    return toolbar_pinned;
}

void screen_configuration::set_toolbar_pinned(bool value)
{
    toolbar_pinned = value;
}

const screen_input_setting_t &screen_configuration::get_input_setting() const
{
    return input_setting;
}

void screen_configuration::set_input_setting(const screen_input_setting_t &value)
{
    input_setting = value;
}

screen_monitor_setting_t screen_configuration::get_monitor_setting(const u32string &monitor_key) const
{
    auto found = monitor_map.find(monitor_key);
    return (found == monitor_map.end()) ? screen_monitor_setting_t{} : found->second;
}

void screen_configuration::set_monitor_pose(const u32string &monitor_key, const easyvrui::vec3_t &position, const easyvrui::vec3_t &rotation, double physical_scale, double curvature)
{
    changed_monitor_set.insert(monitor_key);
    auto &setting = monitor_map[monitor_key];
    setting.has_pose = true;
    setting.position = position;
    setting.rotation = rotation;
    setting.physical_scale = physical_scale;
    setting.curvature = curvature;
}

void screen_configuration::reset_monitor_pose(const u32string &monitor_key)
{
    changed_monitor_set.insert(monitor_key);
    auto found = monitor_map.find(monitor_key);

    if(found == monitor_map.end())
    {
        return;
    }

    auto &setting = found->second;
    setting.has_pose = false;
    setting.position = {};
    setting.rotation = {};
    setting.physical_scale = 0.0;
    setting.curvature = 0.0;
}