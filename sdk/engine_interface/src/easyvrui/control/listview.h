#pragma once

#include "engine_interface_api.h"
#include "listview_column.h"
#include "listview_column_collection.h"
#include "listview_item.h"
#include "listview_item_collection.h"
#include "render/render_context.h"
#include "selection_control.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    class listview : public selection_control
    {
        private:
            friend class listview_column;
            friend class listview_column_collection;
            friend class listview_item_collection;
            friend class ui_runtime;
            friend class control_access;

            struct layout_t
            {
                double width = 0.0;
                double height = 0.0;
                double body_width = 0.0;
                double body_height = 0.0;
                double header = 0.0;
                uint64_t visible_count = 1u;
                uint64_t row_maximum = 0u;
                uint64_t column_maximum = 0u;
            };

            enum class drag_type_t
            {
                none,
                vertical,
                horizontal,
                column
            };

            static constexpr uint64_t DEFAULT_ROW_HEIGHT = 30u;
            static constexpr uint64_t DEFAULT_HEADER_HEIGHT = 32u;
            static constexpr double ICON_PADDING = 4.0;
            static constexpr double RESIZE_MARGIN = 4.0;
            static constexpr std::chrono::milliseconds DOUBLE_CLICK_INTERVAL{400};
            listview_column_collection column_list;
            listview_item_collection item_list;
            std::vector<uint64_t> column_offset{0u};
            std::vector<std::shared_ptr<listview_item>> selected_item_list;
            std::shared_ptr<listview_item> selected_item;
            std::weak_ptr<listview_item> anchor;
            std::weak_ptr<listview_item> last_click;
            std::chrono::steady_clock::time_point last_click_time{};
            int64_t selected_index = -1;
            uint64_t row_height = DEFAULT_ROW_HEIGHT;
            uint64_t header_height = DEFAULT_HEADER_HEIGHT;
            uint64_t scroll_offset = 0u;
            uint64_t horizontal_offset = 0u;
            std::optional<size_t> hover_row;
            std::optional<size_t> hover_column;
            std::optional<size_t> pressed_row;
            std::optional<size_t> pressed_column;
            size_t resize_column = 0u;
            uint64_t resize_width = 0u;
            double drag_origin = 0.0;
            double drag_offset = 0.0;
            drag_type_t drag_type = drag_type_t::none;
            bool multi_select = false;

            layout_t get_layout() const;
            render_rectangle_t get_scrollbar_track(const layout_t &layout, bool vertical) const;
            render_rectangle_t get_scrollbar_thumb(const layout_t &layout, bool vertical) const;
            std::optional<size_t> get_column_at(double left, double top) const;
            uint64_t get_horizontal_scroll_offset() const;
            void set_horizontal_scroll_offset(uint64_t value);
            void reveal_item(size_t index);
            void notify_column_list_changed(bool emit = true, const std::shared_ptr<listview_column> &column = {}, size_t index = 0u);
            void notify_column_width_changed(listview_column &column);
            void notify_item_list_changed(const std::shared_ptr<listview_item> &item = {}, size_t index = 0u);
            void update_selection(std::shared_ptr<listview_item> item, std::vector<std::shared_ptr<listview_item>> value);
            void activate_item(size_t index, bool extend, bool toggle);
            void render_text(render_context &context, const std::u32string &value, const render_rectangle_t &rectangle) const;
            void render_cell(render_context &context, const listview_item &item, size_t column, render_rectangle_t rectangle) const;
            bool begin_scrollbar_drag(double left, double top);
            void update_scrollbar_drag(double left, double top);
            void end_scrollbar_drag();

        protected:
            ENGINE_INTERFACE_API std::optional<size_t> get_item_index_at(double left, double top) const;
            ENGINE_INTERFACE_API uint64_t get_scroll_offset() const;
            ENGINE_INTERFACE_API uint64_t get_maximum_scroll_offset() const;
            ENGINE_INTERFACE_API void set_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API void refresh_layout() override;
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<listview_column_event_args_t> on_column_list_changed;
            event_container<listview_column_event_args_t> on_column_width_changed;
            event_container<listview_column_event_args_t> on_column_click;
            event_container<listview_item_event_args_t> on_item_list_changed;
            event_container<event_args_t> on_selection_changed;
            event_container<listview_item_event_args_t> on_row_double_click;
            event_container<event_args_t> on_row_height_changed;
            event_container<event_args_t> on_header_height_changed;

            ENGINE_INTERFACE_API explicit listview(const std::u32string &name);
            ENGINE_INTERFACE_API listview_column_collection &get_column_list();
            ENGINE_INTERFACE_API const listview_column_collection &get_column_list() const;
            ENGINE_INTERFACE_API listview_item_collection &get_item_list();
            ENGINE_INTERFACE_API const listview_item_collection &get_item_list() const;
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API bool is_blank_at(double left, double top) const override;
            ENGINE_INTERFACE_API void clear_selection() override;
            ENGINE_INTERFACE_API void select_item(size_t index, bool extend = false, bool toggle = false);
            ENGINE_INTERFACE_API virtual int64_t get_selected_index() const;
            ENGINE_INTERFACE_API virtual void set_selected_index(int64_t value);
            ENGINE_INTERFACE_API virtual listview_item *get_selected_item() const;
            ENGINE_INTERFACE_API virtual void set_selected_item(listview_item *value);
            ENGINE_INTERFACE_API virtual const std::vector<std::shared_ptr<listview_item>> &get_selected_item_list() const;
            ENGINE_INTERFACE_API virtual bool get_multi_select() const;
            ENGINE_INTERFACE_API virtual void set_multi_select(bool value);
            ENGINE_INTERFACE_API virtual uint64_t get_row_height() const;
            ENGINE_INTERFACE_API virtual void set_row_height(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_header_height() const;
            ENGINE_INTERFACE_API virtual void set_header_height(uint64_t value);
            ENGINE_INTERFACE_API uint64_t get_visible_row_count() const;
            ENGINE_INTERFACE_API bool get_vertical_scrollbar_visible() const;
            ENGINE_INTERFACE_API bool get_horizontal_scrollbar_visible() const;
    };
}