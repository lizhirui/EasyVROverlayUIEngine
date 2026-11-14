#pragma once

#include "engine_interface_api.h"
#include "selection_control.h"
#include "event/event_container.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace easyvr
{
    struct tree_node_t
    {
        std::u32string name;
        std::u32string text;
        std::vector<tree_node_t> child_list;
    };

    class treeview : public selection_control
    {
        private:
            friend class ui_runtime;
            friend class control_access;
            static constexpr uint64_t ROW_HEIGHT = 30u;
            static constexpr double INDENT_WIDTH = 22.0;
            static constexpr double GLYPH_WIDTH = 18.0;
            static constexpr std::chrono::milliseconds DOUBLE_CLICK_INTERVAL{400};
            std::vector<tree_node_t> node_list;
            std::vector<std::pair<const tree_node_t *, size_t>> visible_node_list;
            std::set<std::u32string> expanded_name_set;
            std::u32string selected_node;
            uint64_t scroll_offset = 0u;
            int64_t hovered_index = -1;
            int64_t pressed_index = -1;
            double pressed_left = 0.0;
            std::u32string last_click_node;
            std::chrono::steady_clock::time_point last_click_time;
            bool scrollbar_drag = false;
            double scrollbar_drag_start_y = 0.0;
            double scrollbar_drag_start_top = 0.0;

            void validate_node_list(const std::vector<tree_node_t> &value, std::set<std::u32string> &name_set) const;
            void append_visible_node_list(const std::vector<tree_node_t> &value, size_t depth);
            void rebuild_visible_node_list();
            const tree_node_t *find_node(const std::u32string &name) const;
            double get_scrollbar_thumb_height() const;
            int64_t get_row_at(double left, double top) const;
            void emit_node_event(event_container<event_data_t &> &handler, const std::u32string &event_name, const std::u32string &node_name);

        protected:
            ENGINE_INTERFACE_API virtual uint64_t get_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void set_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_maximum_scroll_offset() const;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_node_list_changed;
            event_container<event_data_t &> on_selection_changed;
            event_container<event_data_t &> on_node_expanded;
            event_container<event_data_t &> on_node_collapsed;
            event_container<event_data_t &> on_node_activated;
            event_container<event_data_t &> on_scroll_offset_changed;

            ENGINE_INTERFACE_API explicit treeview(const std::u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const std::vector<tree_node_t> &get_node_list() const;
            ENGINE_INTERFACE_API virtual void set_node_list(std::vector<tree_node_t> value);
            ENGINE_INTERFACE_API virtual const std::u32string &get_selected_node() const;
            ENGINE_INTERFACE_API virtual void set_selected_node(const std::u32string &value);
            ENGINE_INTERFACE_API void clear_selection() override;
            ENGINE_INTERFACE_API bool is_blank_at(double local_left, double local_top) const override;
            ENGINE_INTERFACE_API virtual uint64_t get_row_height() const;
            ENGINE_INTERFACE_API virtual bool get_vertical_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual bool begin_scrollbar_drag(double local_x, double local_y);
            ENGINE_INTERFACE_API virtual void update_scrollbar_drag(double local_x, double local_y);
            ENGINE_INTERFACE_API virtual void end_scrollbar_drag();
            ENGINE_INTERFACE_API virtual bool get_node_expanded(const std::u32string &name) const;
            ENGINE_INTERFACE_API virtual void set_node_expanded(const std::u32string &name, bool value);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"selected_node", &treeview::get_selected_node, &treeview::set_selected_node);
                callback(U"scroll_offset", &treeview::get_scroll_offset, &treeview::set_scroll_offset);
            }
    };
}