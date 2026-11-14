#pragma once

#include "engine_interface_api.h"
#include "container_control.h"
#include "tabpage_collection.h"
#include "common/value.h"
#include "render/render_style.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvr
{
    using std::optional;
    using std::u32string;
    using std::vector;
    class tabpage;

    enum class tab_position_t
    {
        top,
        bottom,
        left,
        right
    };

    class tabcontrol : public container_control
    {
        private:
            friend class control_access;
            friend class ui_runtime;
            static constexpr int64_t NO_SELECTION_INDEX = -1;
            static constexpr double TAB_TEXT_PADDING = 12.0;
            static constexpr double TAB_MINIMUM_EXTENT = 48.0;
            static constexpr double TAB_SCROLL_BUTTON_EXTENT = 24.0;
            static constexpr double TAB_CLOSE_BUTTON_EXTENT = 24.0;
            static constexpr double TAB_CLOSE_ICON_PADDING = 8.0;
            static constexpr size_t FOCUS_TARGET_HEADER = 0u;
            static constexpr size_t FOCUS_TARGET_PREVIOUS = 1u;
            static constexpr size_t FOCUS_TARGET_NEXT = 2u;
            static constexpr size_t FOCUS_TARGET_COUNT = 3u;
            int64_t selected_index = NO_SELECTION_INDEX;
            mutable size_t first_visible_index = 0u;
            mutable vector<double> tab_extent_cache;
            mutable vector<u32string> tab_text_cache;
            tab_position_t tab_position = tab_position_t::top;
            uint64_t tab_size = render_style::DEFAULT_TAB_SIZE;
            bool page_close_button_visible = false;
            font_t tab_font;
            uint32_t tab_foreground_color = render_style::TEXT_FOREGROUND_COLOR;
            uint32_t tab_background_color = render_style::CONTROL_BACKGROUND_COLOR;
            uint32_t selected_tab_foreground_color = render_style::SELECTED_TEXT_FOREGROUND_COLOR;
            uint32_t selected_tab_background_color = render_style::SELECTED_ITEM_BACKGROUND_COLOR;
            friend class tabpage_collection;

            void handle_page_inserted(size_t index);
            void handle_page_removed(size_t index);
            void handle_page_list_cleared();
            double get_tab_extent(size_t index) const;
            double get_tab_view_extent(double extent) const;
            double get_scroll_button_extent(double extent) const;
            optional<double> get_header_offset(double left, double top, const rectangle_t &rectangle) const;
            optional<size_t> get_close_index_at(double left, double top, const rectangle_t &rectangle) const;
            void request_page_close(size_t index);
            size_t get_focus_target_at(double left, double top, const rectangle_t &rectangle) const;
            void scroll_header(int32_t direction);
            void ensure_selected_visible();

        protected:
            ENGINE_INTERFACE_API size_t get_focus_target_count() const override;
            ENGINE_INTERFACE_API virtual size_t get_focus_target_at(double left, double top) const;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void process_change_completed(const property_container &previous, const property_container &current) override;
            ENGINE_INTERFACE_API optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API optional<int64_t> get_selection_index_at(double left, double top, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            tabpage_collection tabpage_list;
            event_container<event_data_t &> on_selected_index_changed;
            event_container<event_data_t &> on_tab_position_changed;
            event_container<event_data_t &> on_tab_size_changed;
            event_container<event_data_t &> on_tab_font_changed;
            event_container<event_data_t &> on_tab_foreground_color_changed;
            event_container<event_data_t &> on_tab_background_color_changed;
            event_container<event_data_t &> on_selected_tab_foreground_color_changed;
            event_container<event_data_t &> on_selected_tab_background_color_changed;
            event_container<event_data_t &> on_page_added;
            event_container<event_data_t &> on_page_removed;
            event_container<event_data_t &> on_page_text_changed;
            event_container<event_data_t &> on_page_close;
            event_container<event_data_t &> on_page_close_button_visible_changed;
            event_container<event_data_t &> on_selection_changed;

            ENGINE_INTERFACE_API explicit tabcontrol(const u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual int64_t get_selected_index() const;
            ENGINE_INTERFACE_API virtual void set_selected_index(int64_t value);
            ENGINE_INTERFACE_API virtual tabpage *get_selected_page() const;
            ENGINE_INTERFACE_API virtual tab_position_t get_tab_position() const;
            ENGINE_INTERFACE_API virtual void set_tab_position(tab_position_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_tab_size() const;
            ENGINE_INTERFACE_API virtual void set_tab_size(uint64_t value);
            ENGINE_INTERFACE_API virtual bool get_page_close_button_visible() const;
            ENGINE_INTERFACE_API virtual void set_page_close_button_visible(bool value);
            ENGINE_INTERFACE_API virtual const font_t &get_tab_font() const;
            ENGINE_INTERFACE_API virtual void set_tab_font(const font_t &value);
            ENGINE_INTERFACE_API virtual uint32_t get_tab_foreground_color() const;
            ENGINE_INTERFACE_API virtual void set_tab_foreground_color(uint32_t value);
            ENGINE_INTERFACE_API virtual uint32_t get_tab_background_color() const;
            ENGINE_INTERFACE_API virtual void set_tab_background_color(uint32_t value);
            ENGINE_INTERFACE_API virtual uint32_t get_selected_tab_foreground_color() const;
            ENGINE_INTERFACE_API virtual void set_selected_tab_foreground_color(uint32_t value);
            ENGINE_INTERFACE_API virtual uint32_t get_selected_tab_background_color() const;
            ENGINE_INTERFACE_API virtual void set_selected_tab_background_color(uint32_t value);
            ENGINE_INTERFACE_API vector<control *> get_child_list() const override;
            ENGINE_INTERFACE_API vector<control *> get_active_child_list() const override;
            ENGINE_INTERFACE_API bool contains_child(const control &child) const override;
            ENGINE_INTERFACE_API bool contains_child(const u32string &page_name) const override;
            ENGINE_INTERFACE_API size_t get_child_count() const override;
            ENGINE_INTERFACE_API control &get_child(size_t index) const override;
            ENGINE_INTERFACE_API control &get_child(const u32string &page_name) const override;
            ENGINE_INTERFACE_API size_t get_child_index(const control &child) const override;
            ENGINE_INTERFACE_API void insert_child(size_t index, control &child, const u32string &text) override;
            ENGINE_INTERFACE_API void insert_child(size_t index, std::shared_ptr<control> child, const u32string &text) override;
            ENGINE_INTERFACE_API std::shared_ptr<control> remove_child(control &child) override;
            ENGINE_INTERFACE_API void clear_child_list() override;
            ENGINE_INTERFACE_API void set_child_text(control &child, const u32string &text) override;
            ENGINE_INTERFACE_API const u32string &get_child_collection_name() const override;
            ENGINE_INTERFACE_API const u32string &get_child_reference_name() const override;
            ENGINE_INTERFACE_API optional<u32string> get_child_text(const control &child) const override;
            ENGINE_INTERFACE_API optional<u32string> get_selected_child_property_name() const override;
            ENGINE_INTERFACE_API optional<int64_t> get_collection_selected_index() const override;
            ENGINE_INTERFACE_API control *get_selected_child() const override;
            ENGINE_INTERFACE_API bool is_child_active(const control &child) const override;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"selected_index", &tabcontrol::get_selected_index, &tabcontrol::set_selected_index);
                callback(U"tab_position", &tabcontrol::get_tab_position, &tabcontrol::set_tab_position);
                callback(U"tab_size", &tabcontrol::get_tab_size, &tabcontrol::set_tab_size);
                callback(U"page_close_button_visible", &tabcontrol::get_page_close_button_visible, &tabcontrol::set_page_close_button_visible);
                callback(U"tab_font", &tabcontrol::get_tab_font, &tabcontrol::set_tab_font);
                callback(U"tab_foreground_color", &tabcontrol::get_tab_foreground_color, &tabcontrol::set_tab_foreground_color);
                callback(U"tab_background_color", &tabcontrol::get_tab_background_color, &tabcontrol::set_tab_background_color);
                callback(U"selected_tab_foreground_color", &tabcontrol::get_selected_tab_foreground_color, &tabcontrol::set_selected_tab_foreground_color);
                callback(U"selected_tab_background_color", &tabcontrol::get_selected_tab_background_color, &tabcontrol::set_selected_tab_background_color);
            }
    };
}