#pragma once

#include "engine_interface_api.h"
#include "selection_control.h"
#include "tree_node.h"
#include "event/event_container.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    class treeview : public selection_control
    {
        private:
            friend class ui_runtime;
            friend class tree_node;
            friend class tree_node_collection;
            friend class control_access;
            static constexpr uint64_t ROW_HEIGHT = 30u;
            static constexpr double INDENT_WIDTH = 22.0;
            static constexpr double GLYPH_WIDTH = 18.0;
            static constexpr std::chrono::milliseconds DOUBLE_CLICK_INTERVAL{400};
            tree_node_collection node_list;
            std::vector<std::pair<std::shared_ptr<tree_node>, size_t>> visible_node_list;
            tree_node *selected_node = nullptr;
            uint64_t scroll_offset = 0u;
            int64_t hovered_index = -1;
            int64_t pressed_index = -1;
            double pressed_left = 0.0;
            tree_node *last_click_node = nullptr;
            std::chrono::steady_clock::time_point last_click_time;
            bool scrollbar_drag = false;
            double scrollbar_drag_start_y = 0.0;
            double scrollbar_drag_start_top = 0.0;

            void append_visible_node_list(const tree_node_collection &value, size_t depth);
            void rebuild_visible_node_list();
            void notify_node_list_changed();
            void notify_node_expanded(tree_node &item);
            double get_scrollbar_thumb_height() const;
            int64_t get_row_at(double left, double top) const;
            void emit_node_event(event_container<tree_node_event_args_t> &handler, tree_node *node);
            ENGINE_INTERFACE_API virtual bool begin_scrollbar_drag(double local_x, double local_y);
            ENGINE_INTERFACE_API virtual void update_scrollbar_drag(double local_x, double local_y);
            ENGINE_INTERFACE_API virtual void end_scrollbar_drag();

        protected:
            ENGINE_INTERFACE_API void refresh_layout() override;
            ENGINE_INTERFACE_API virtual uint64_t get_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void set_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_maximum_scroll_offset() const;
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_node_list_changed;
            event_container<tree_node_event_args_t> on_selection_changed;
            event_container<tree_node_event_args_t> on_node_expanded;
            event_container<tree_node_event_args_t> on_node_collapsed;
            event_container<tree_node_event_args_t> on_node_activated;

            ENGINE_INTERFACE_API explicit treeview(const std::u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API tree_node_collection &get_node_list();
            ENGINE_INTERFACE_API const tree_node_collection &get_node_list() const;
            ENGINE_INTERFACE_API virtual tree_node *get_selected_node() const;
            ENGINE_INTERFACE_API virtual void set_selected_node(tree_node *value);
            ENGINE_INTERFACE_API void clear_selection() override;
            ENGINE_INTERFACE_API bool is_blank_at(double local_left, double local_top) const override;
            ENGINE_INTERFACE_API virtual uint64_t get_row_height() const;
            ENGINE_INTERFACE_API virtual bool get_vertical_scrollbar_visible() const;
    };
}