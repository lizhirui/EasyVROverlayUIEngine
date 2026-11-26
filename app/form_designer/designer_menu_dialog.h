#pragma once

#include "designer_menu_dialog_ui.h"
#include "design_property_map.h"
#include "designer_control_registry.h"
#include "designer_language.h"
#include "document/design_document.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    class button;
    class checkbox;
    class combobox;
    class image;
    class listbox;
    class textbox;
}

class designer_image_dialog;

class designer_menu_dialog : public designer_menu_dialog_ui
{
    private:
        struct menu_entry_t
        {
            design_node_t node;
            size_t depth = 0u;
            size_t edit_id = 0u;
        };

        static constexpr size_t INDENT_WIDTH = 4u;
        designer_language language;
        std::vector<std::u32string> shortcut_key_list;
        std::vector<menu_entry_t> entry_list;
        std::vector<menu_entry_t> original_list;
        design_node_t original_bar;
        bool has_bar = false;
        bool refreshing = false;
        bool editor_refresh_pending = false;
        bool confirm_pending = false;
        size_t next_edit_id = 1u;
        size_t editor_edit_id = 0u;
        std::shared_ptr<uint8_t> lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        std::function<bool(designer_menu_dialog &, std::u32string &)> writer;

        static const std::u32string &get_entry_type();
        static const std::u32string &get_field_name(designer_property_role_t role);
        static bool get_entry_flag(const menu_entry_t &entry, const std::u32string &name, bool fallback);
        static std::u32string get_entry_text(const menu_entry_t &entry);
        static void set_entry_value(menu_entry_t &entry, const std::u32string &name, design_property_value_t value);
        virtual void append_source(const design_node_t &node, size_t depth);
        virtual size_t get_subtree_end(size_t index) const;
        size_t get_previous_sibling(size_t index) const;
        virtual void normalize_depth();
        virtual void refresh_action_state();
        virtual void refresh_shortcut(const std::u32string &value);
        virtual void shortcut_value_changed(bool clear_modifier);
        virtual void create_shortcut_editor();
        virtual void refresh_icon();
        virtual void choose_icon();
        virtual void refresh_editor();
        virtual void request_editor_refresh();
        virtual void refresh_list(int64_t selection);
        virtual void textbox_value_changed(const std::u32string &name, const std::u32string &value);
        virtual void combobox_value_changed(easyvrui::combobox &option);
        virtual std::shared_ptr<easyvrui::textbox> bind_textbox(const std::u32string &name);
        virtual void bind_option(const std::u32string &name);
        virtual std::u32string get_entry_validation_error() const;
        virtual void validate_entry_list() const;
        virtual void confirm_edit();
        virtual void execute_action(const std::u32string &action);
        virtual void bind_action(const std::u32string &name, const std::u32string &text);

    public:
        explicit designer_menu_dialog(const std::u32string &name);
        ~designer_menu_dialog() override;
        virtual void set_source(const design_node_t &window_node, std::function<bool(designer_menu_dialog &, std::u32string &)> callback);
        virtual void apply_to_document(design_document &document, uint64_t window_key) const;
        virtual std::vector<design_node_t> get_menuitem_list() const;
};