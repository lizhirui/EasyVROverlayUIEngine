#pragma once

#include <easyvrui/geometry/vec3.h>
#include <filesystem>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <vector>

struct screen_monitor_setting_t
{
    bool has_pose = false;
    easyvrui::vec3_t position;
    easyvrui::vec3_t rotation;
    double physical_scale = 0.0;
    double curvature = 0.0;
};

struct screen_input_setting_t
{
    bool accept_pointer = true;
    bool accept_keyboard = true;
    bool enable_virtual_keyboard = true;
    bool enable_ime = false;
};

class screen_configuration
{
    private:
        std::filesystem::path config_path;
        std::map<std::u32string, screen_monitor_setting_t> monitor_map;
        std::set<std::u32string> changed_monitor_set;
        screen_input_setting_t input_setting;
        screen_input_setting_t saved_input_setting;
        std::vector<std::u32string> invalid_monitor_key_list;
        bool toolbar_pinned = false;
        bool saved_toolbar_pinned = false;

        static std::filesystem::path get_default_path();
        static bool is_finite_pose(const screen_monitor_setting_t &setting);
        static void write_configuration_json(std::ostream &output, const std::string &formatted);
        bool write_configuration() const;

    public:
        explicit screen_configuration(const std::filesystem::path &path = {});
        bool load();
        const std::vector<std::u32string> &get_invalid_monitor_key_list() const;
        bool save();
        bool get_toolbar_pinned() const;
        void set_toolbar_pinned(bool value);
        const screen_input_setting_t &get_input_setting() const;
        void set_input_setting(const screen_input_setting_t &value);
        screen_monitor_setting_t get_monitor_setting(const std::u32string &monitor_key) const;
        void set_monitor_pose(const std::u32string &monitor_key, const easyvrui::vec3_t &position, const easyvrui::vec3_t &rotation, double physical_scale, double curvature);
        void reset_monitor_pose(const std::u32string &monitor_key);
};