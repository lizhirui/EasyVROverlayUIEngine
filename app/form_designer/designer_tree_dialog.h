#pragma once

#include "designer_tree_dialog_ui.h"
#include "designer_language.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    class button;
    class label;
    class listbox;
    class textbox;
}

class designer_tree_dialog : public designer_tree_dialog_ui
{
    private:
        struct node_entry_t
        {
            easyvrui::tree_node_t node;
            size_t depth = 0u;
            size_t edit_id = 0u;
        };

        static constexpr size_t INDENT_WIDTH = 4u;
        designer_language language;
        std::vector<node_entry_t> entry_list;
        std::function<bool(designer_tree_dialog &, std::u32string &)> writer;
        std::shared_ptr<uint8_t> lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        size_t next_edit_id = 1u;
        size_t editor_edit_id = 0u;
        size_t source_revision = 0u;
        bool refreshing = false;
        bool editor_refresh_pending = false;
        bool confirm_pending = false;

        static void validate_source(const std::vector<easyvrui::tree_node_t> &value);
        virtual void validate_entry_list() const;
        virtual size_t get_subtree_end(size_t index) const;
        virtual std::optional<size_t> get_previous_sibling(size_t index) const;
        virtual std::optional<size_t> get_next_sibling(size_t index) const;
        virtual std::optional<size_t> get_parent_index(size_t index) const;
        virtual void refresh_action_state();
        virtual void refresh_editor();
        virtual void request_editor_refresh();
        virtual void refresh_list(int64_t selection);
        virtual void textbox_value_changed();
        virtual std::shared_ptr<easyvrui::textbox> bind_textbox(const std::u32string &name);
        virtual void confirm_edit();
        virtual void execute_action(const std::u32string &action);
        virtual void bind_action(const std::u32string &name, const std::u32string &text);

    public:
        explicit designer_tree_dialog(const std::u32string &name);
        ~designer_tree_dialog() override;
        virtual void set_source(const std::vector<easyvrui::tree_node_t> &node_list, std::function<bool(designer_tree_dialog &, std::u32string &)> callback);
        virtual std::vector<easyvrui::tree_node_t> get_node_list() const;
};