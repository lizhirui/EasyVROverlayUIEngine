#pragma once

#include "easyvr/control/control.h"
#include "easyvr/control/grid.h"
#include "easyvr/control/property.h"
#include "easyvr/control/treeview.h"
#include <functional>
#include <filesystem>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class drawing_image;

struct designer_property_t
{
    std::u32string name;
    easyvr::property_value value;
    bool read_only = false;
    bool mixed = false;
    std::unordered_map<std::string, std::vector<easyvr::grid_value_t>> choice_list;
    std::u32string action;
    bool multi_choice = false;
    easyvr::property_value default_value;
};

class designer_control_registry
{
    private:
        struct entry_t
        {
            std::function<std::shared_ptr<easyvr::control>(const std::u32string &)> factory;
            std::vector<std::u32string> event_list;
        };

        std::unordered_map<std::u32string, entry_t> entry_map;
        std::vector<std::u32string> type_list;
        mutable std::unordered_map<std::u32string, easyvr::property_container> default_property_cache;

        const easyvr::property_container &get_default_property_container(const easyvr::control &item) const;

    public:
        designer_control_registry();
        void register_control(const std::u32string &type, std::function<std::shared_ptr<easyvr::control>(const std::u32string &)> factory, std::vector<std::u32string> event_list = {});
        bool contains(const std::u32string &type) const;
        const std::vector<std::u32string> &get_type_list() const;
        std::shared_ptr<easyvr::control> create_control(const std::u32string &type, const std::u32string &name, bool design_mode = false) const;
        void apply_property_map(easyvr::control &item, const easyvr::property_container &value, const std::filesystem::path &base_directory = {}) const;
        std::vector<designer_property_t> get_property_list(const easyvr::control &item) const;
        std::vector<std::u32string> get_event_list(const std::u32string &type) const;
};