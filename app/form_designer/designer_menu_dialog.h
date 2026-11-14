#pragma once

#include "designer_language.h"
#include "document/design_document.h"
#include "easyvr/control/window.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvr
{
    class button;
    class checkbox;
    class combobox;
    class image;
    class listbox;
    class textbox;
}

class designer_image_dialog;

class designer_menu_dialog : public easyvr::window
{
    private:
        struct menu_entry_t
        {
            design_node_t node;
            size_t depth = 0u;
            size_t edit_id = 0u;
        };

        static constexpr uint64_t WINDOW_WIDTH = 1200u;
        static constexpr uint64_t WINDOW_HEIGHT = 720u;
        static constexpr uint64_t MARGIN = 36u;
        static constexpr uint64_t FIELD_LEFT = 650u;
        static constexpr uint64_t FIELD_WIDTH = 330u;
        static constexpr uint64_t FIELD_TOP = 100u;
        static constexpr uint64_t FIELD_PITCH = 58u;
        static constexpr uint64_t FIELD_HEIGHT = 36u;
        static constexpr uint64_t LIST_WIDTH = 470u;
        static constexpr uint64_t LIST_TOP = 158u;
        static constexpr uint64_t LIST_HEIGHT = 450u;
        static constexpr uint64_t ACTION_TOP = 646u;
        static constexpr uint64_t ACTION_WIDTH = 128u;
        static constexpr uint64_t ACTION_HEIGHT = 42u;
        static constexpr uint64_t NAVIGATION_WIDTH = 76u;
        static constexpr uint64_t ACTION_GAP = 12u;
        static constexpr size_t INDENT_WIDTH = 4u;
        static constexpr uint64_t ICON_LEFT = 1020u;
        static constexpr uint64_t ICON_TOP = 144u;
        static constexpr uint64_t ICON_SIZE = 128u;
        designer_language language;
        std::shared_ptr<easyvr::listbox> listbox_menu;
        std::shared_ptr<easyvr::textbox> textbox_name;
        std::shared_ptr<easyvr::textbox> textbox_text;
        std::shared_ptr<easyvr::combobox> combobox_shortcut;
        std::vector<std::shared_ptr<easyvr::checkbox>> shortcut_modifier_list;
        std::vector<std::u32string> shortcut_key_list;
        std::shared_ptr<easyvr::image> image_icon;
        std::shared_ptr<easyvr::button> button_choose_icon;
        std::shared_ptr<designer_image_dialog> icon_picker;
        std::vector<std::shared_ptr<easyvr::combobox>> option_list;
        std::vector<std::shared_ptr<easyvr::button>> action_list;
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

        static bool get_entry_flag(const menu_entry_t &entry, const std::u32string &name, bool fallback);
        static std::u32string get_entry_text(const menu_entry_t &entry);
        static void set_entry_value(menu_entry_t &entry, const std::u32string &name, easyvr::property_value value);
        virtual void append_source(const design_node_t &node, size_t depth);
        virtual size_t get_subtree_end(size_t index) const;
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
        virtual void combobox_value_changed(size_t index);
        virtual std::shared_ptr<easyvr::textbox> create_textbox(const std::u32string &name, uint64_t row);
        virtual void create_option(const std::u32string &name, uint64_t row);
        virtual void validate_entry_list() const;
        virtual void confirm_edit();
        virtual void execute_action(const std::u32string &action);
        virtual void create_action(const std::u32string &name, const std::u32string &text, const easyvr::rectangle_t &rectangle);

    public:
        explicit designer_menu_dialog(const std::u32string &name);
        ~designer_menu_dialog() override;
        virtual void set_source(const design_node_t &window_node, std::function<bool(designer_menu_dialog &, std::u32string &)> callback);
        virtual void apply_to_document(design_document &document, uint64_t window_key) const;
        virtual std::vector<design_node_t> get_menuitem_list() const;
};