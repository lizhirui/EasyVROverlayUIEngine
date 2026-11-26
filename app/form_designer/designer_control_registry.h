#pragma once

#include <easyvrui.h>
#include "design_property_map.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

enum class designer_value_type_t
{
    text,
    boolean,
    uint32,
    uint64,
    int32,
    int64,
    number,
    rgba,
    text_list,
    rectangle,
    font,
    datetime,
    vector3,
    reference_object,
    reference_set,
    tab_position,
    grid_selection_mode,
    startup_position,
    collection,
    image,
    icon
};

enum class designer_editor_type_t
{
    text,
    number,
    boolean,
    color,
    font,
    datetime,
    choice,
    multi_choice,
    structure,
    image,
    icon,
    collection
};

enum class designer_node_type_t
{
    control,
    surface,
    menu,
    page,
    page_container
};

enum class designer_content_type_t
{
    none,
    item,
    table,
    tree,
    toolbar
};

enum class designer_property_role_t
{
    none,
    identity,
    geometry,
    visibility,
    selection,
    text,
    availability,
    shortcut,
    separator,
    checkable,
    checked,
    asset,
    physical_scale
};

enum class designer_apply_phase_t
{
    all,
    before_children,
    after_children
};

enum class designer_range_role_t
{
    none,
    minimum,
    maximum,
    value
};

struct designer_property_t
{
    std::u32string name;
    design_property_value_t value;
    bool read_only = false;
    bool mixed = false;
    std::unordered_map<std::string, std::vector<easyvrui::grid_value_t>> choice_list;
    std::u32string action;
    bool multi_choice = false;
    design_property_value_t default_value;
    designer_value_type_t type = designer_value_type_t::text;
    designer_editor_type_t editor = designer_editor_type_t::text;
    designer_property_role_t role = designer_property_role_t::none;
    std::optional<design_property_value_t> design_value;
    std::shared_ptr<const drawing_image> runtime_asset;
    std::optional<design_property_value_t> runtime_value;
};

struct designer_property_definition_t
{
    std::u32string name;
    designer_value_type_t type = designer_value_type_t::text;
    designer_editor_type_t editor = designer_editor_type_t::text;
    designer_property_role_t role = designer_property_role_t::none;
    size_t value_index = 0u;
    bool read_only = false;
    bool persisted = true;
    designer_apply_phase_t phase = designer_apply_phase_t::before_children;
    std::function<design_property_value_t(const easyvrui::control &)> getter;
    std::function<void(easyvrui::control &, const design_property_value_t &)> setter;
    std::u32string setter_name;
    designer_range_role_t range_role = designer_range_role_t::none;
    std::unordered_map<std::string, std::vector<easyvrui::grid_value_t>> choice_list;
    std::u32string action;
    bool multi_choice = false;
    bool menu_editor = false;
    std::string enum_type;
};

struct designer_control_registration_t
{
    bool toolbox_visible = true;
    std::function<std::shared_ptr<easyvrui::control>(const std::u32string &)> preview_factory;
    std::function<void(easyvrui::render_context &, const easyvrui::render_rectangle_t &)> toolbox_renderer;
    designer_node_type_t node_type = designer_node_type_t::control;
    designer_content_type_t content_type = designer_content_type_t::none;
    bool text_cell_only = false;
    std::u32string default_child_type;
    std::u32string collection_name;
    std::u32string reference_name;
    std::function<void(easyvrui::container_control &, std::shared_ptr<easyvrui::control>, const std::u32string &)> add_control;
    std::function<easyvrui::control *(const easyvrui::container_control &)> get_selected_control;
};

class designer_control_registry
{
    private:
        class definition_builder;

        struct entry_t
        {
            std::function<std::shared_ptr<easyvrui::control>(const std::u32string &)> factory;
            std::vector<designer_property_definition_t> definition_list;
            designer_control_registration_t registration;
        };

        std::unordered_map<std::u32string, entry_t> entry_map;
        std::vector<std::u32string> type_list;
        mutable std::unordered_map<std::u32string, design_property_map> default_property_cache;

    public:
        designer_control_registry();
        void register_control(const std::u32string &type, std::function<std::shared_ptr<easyvrui::control>(const std::u32string &)> factory, std::vector<designer_property_definition_t> definition_list = {}, designer_control_registration_t registration = {});
        void add_control(easyvrui::container_control &owner, std::shared_ptr<easyvrui::control> item, const std::u32string &text) const;
        easyvrui::control *get_selected_control(const easyvrui::container_control &owner) const;
        bool contains(const std::u32string &type) const;
        const std::vector<std::u32string> &get_type_list() const;
        std::vector<std::u32string> get_toolbox_type_list() const;
        const std::u32string &get_type_name(designer_node_type_t node_type) const;
        const designer_control_registration_t &get_registration(const std::u32string &type) const;
        std::shared_ptr<easyvrui::control> create_control(const std::u32string &type, const std::u32string &name, bool design_mode = false) const;
        const std::vector<designer_property_definition_t> &get_property_definition_list(const std::u32string &type) const;
        const std::u32string &get_property_name(const std::u32string &type, designer_property_role_t role) const;
        design_property_map get_property_map(const easyvrui::control &item) const;
        const design_property_map &get_default_property_map(const std::u32string &type) const;
        std::u32string get_property_validation_error(const easyvrui::control &item, const design_property_map &value) const;
        void apply_property_map(easyvrui::control &item, const design_property_map &value, const std::filesystem::path &base_directory = {}, designer_apply_phase_t phase = designer_apply_phase_t::all) const;
        std::vector<designer_property_t> get_property_list(const easyvrui::control &item, bool runtime = false) const;
};