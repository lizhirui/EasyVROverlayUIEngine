#pragma once

#include "engine_interface_api.h"
#include "selection_control.h"
#include "common/error.h"
#include "render/render_context.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

class drawing_image;

namespace easyvr
{
    using grid_value_t = std::variant<std::u32string, int64_t, double, bool>;

    struct grid_column_t
    {
        static constexpr uint64_t DEFAULT_WIDTH = 160u;
        std::u32string text;
        uint64_t width = DEFAULT_WIDTH;
        bool editable = true;
    };

    struct grid_cell_t
    {
        uint64_t row = 0u;
        uint64_t column = 0u;

        bool operator==(const grid_cell_t &) const = default;
    };

    enum class grid_selection_mode_t
    {
        cell,
        row
    };

    struct grid_cell_render_t
    {
        grid_cell_t cell;
        render_rectangle_t rectangle;
        grid_value_t value;
        bool selected = false;
        bool hovered = false;
        bool editing = false;
    };

    class grid : public selection_control
    {
        private:
            friend class control_access;
            friend class ui_runtime;
            class implementation;
            std::unique_ptr<implementation> state;

            struct layout_t
            {
                double width = 0.0;
                double height = 0.0;
                double header = 0.0;
                double body_width = 0.0;
                double body_height = 0.0;
                uint64_t visible_row_count = 1u;
                uint64_t maximum_row_offset = 0u;
                uint64_t maximum_column_offset = 0u;
                bool vertical = false;
                bool horizontal = false;
            };

            struct scrollbar_geometry_t
            {
                render_rectangle_t track;
                render_rectangle_t thumb;
                double travel = 0.0;
                uint64_t maximum = 0u;
            };

            layout_t get_layout() const;
            scrollbar_geometry_t get_scrollbar_geometry(bool vertical) const;
            int64_t get_header_column_at(double left, double top) const;
            int64_t get_column_boundary_at(double left, double top) const;
            void rebuild_column_offset();
            void clamp_view();
            void update_hover(double left, double top);
            void emit_cell_event(event_container<event_data_t &> &handler, const std::u32string &name, grid_cell_t cell, const grid_value_t *value = nullptr);
            bool fail_edit(const std::u32string &message);
            bool fail_edit(error_key_t key, const std::source_location &location = std::source_location::current());
            void set_user_edit_text(const std::u32string &value);
            bool begin_choice(uint64_t row, uint64_t column);
            bool commit_choice(int64_t index);
            void close_choice_popup();
            render_rectangle_t get_choice_popup_rectangle() const;
            int64_t get_choice_index_at(double left, double top) const;
            void refresh_editor_focus(bool acquire);
            void refresh_editor_viewport() const;
            void finish_cell_activation();
            void activate_cell(grid_cell_t cell, bool extend, bool toggle);
            void render_scrollbar(render_context &context, const render_rectangle_t &rectangle, bool vertical) const;

        protected:
            ENGINE_INTERFACE_API virtual uint64_t get_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void set_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_horizontal_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_maximum_scroll_offset() const;
            ENGINE_INTERFACE_API virtual uint64_t get_maximum_horizontal_scroll_offset() const;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API grid(const std::u32string &name, const std::u32string &type);
            ENGINE_INTERFACE_API virtual void set_horizontal_scrollbar_enabled(bool value);
            ENGINE_INTERFACE_API virtual void remap_row_selection(uint64_t row_count, const std::function<std::optional<uint64_t>(uint64_t)> &mapper);
            ENGINE_INTERFACE_API virtual grid_value_t read_cell_value(uint64_t row, uint64_t column) const;
            ENGINE_INTERFACE_API virtual bool write_cell_value(uint64_t row, uint64_t column, const grid_value_t &value, std::u32string &error);
            ENGINE_INTERFACE_API virtual bool get_cell_value_choice_list(uint64_t row, uint64_t column, std::vector<grid_value_t> &choice_list) const;
            ENGINE_INTERFACE_API virtual std::shared_ptr<const drawing_image> get_row_icon(uint64_t row) const;
            ENGINE_INTERFACE_API virtual void render_cell(render_context &context, const grid_cell_render_t &cell) const;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void process_change_completed(const property_container &previous, const property_container &current) override;
            ENGINE_INTERFACE_API rectangle_t get_input_rectangle() const override;
            ENGINE_INTERFACE_API text_editor *get_editor() override;
            ENGINE_INTERFACE_API const text_editor *get_editor() const override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            using value_provider_t = std::function<grid_value_t(uint64_t, uint64_t)>;
            using value_writer_t = std::function<bool(uint64_t, uint64_t, const grid_value_t &, std::u32string &)>;
            using cell_renderer_t = std::function<void(render_context &, const grid_cell_render_t &)>;
            using edit_validator_t = std::function<bool(grid_cell_t, const grid_value_t &, std::u32string &)>;
            event_container<event_data_t &> on_column_list_changed;
            event_container<event_data_t &> on_column_width_changed;
            event_container<event_data_t &> on_column_click;
            event_container<event_data_t &> on_selection_changed;
            event_container<event_data_t &> on_cell_double_click;
            event_container<event_data_t &> on_cell_value_changed;
            event_container<event_data_t &> on_scroll_offset_changed;
            event_container<event_data_t &> on_horizontal_scroll_offset_changed;
            event_container<event_data_t &> on_row_height_changed;
            event_container<event_data_t &> on_header_height_changed;
            event_container<event_data_t &> on_edit_started;
            event_container<event_data_t &> on_edit_committed;
            event_container<event_data_t &> on_edit_cancelled;
            event_container<event_data_t &> on_edit_failed;

            ENGINE_INTERFACE_API explicit grid(const std::u32string &name);
            ENGINE_INTERFACE_API ~grid() override;
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const std::vector<grid_column_t> &get_column_list() const;
            ENGINE_INTERFACE_API virtual void set_column_list(std::vector<grid_column_t> value);
            ENGINE_INTERFACE_API virtual uint64_t get_row_count() const;
            ENGINE_INTERFACE_API virtual void set_row_count(uint64_t value);
            ENGINE_INTERFACE_API virtual grid_value_t get_cell_value(uint64_t row, uint64_t column) const;
            ENGINE_INTERFACE_API virtual void set_cell_value(uint64_t row, uint64_t column, grid_value_t value);
            ENGINE_INTERFACE_API virtual void set_data_provider(uint64_t row_count, value_provider_t reader, value_writer_t writer = {});
            ENGINE_INTERFACE_API virtual void set_cell_renderer(cell_renderer_t renderer);
            ENGINE_INTERFACE_API virtual void set_edit_validator(edit_validator_t validator);
            ENGINE_INTERFACE_API virtual void refresh_data();
            ENGINE_INTERFACE_API static std::u32string get_value_text(const grid_value_t &value);
            ENGINE_INTERFACE_API virtual std::optional<grid_cell_t> get_cell_at(double local_left, double local_top) const;
            ENGINE_INTERFACE_API virtual render_rectangle_t get_cell_rectangle(uint64_t row, uint64_t column) const;
            ENGINE_INTERFACE_API virtual grid_selection_mode_t get_selection_mode() const;
            ENGINE_INTERFACE_API virtual void set_selection_mode(grid_selection_mode_t value);
            ENGINE_INTERFACE_API virtual bool get_multi_select() const;
            ENGINE_INTERFACE_API virtual void set_multi_select(bool value);
            ENGINE_INTERFACE_API virtual const std::vector<grid_cell_t> &get_selected_cell_list() const;
            ENGINE_INTERFACE_API virtual bool get_cell_selected(uint64_t row, uint64_t column) const;
            ENGINE_INTERFACE_API virtual void select_cell(uint64_t row, uint64_t column, bool extend = false, bool toggle = false);
            ENGINE_INTERFACE_API void clear_selection() override;
            ENGINE_INTERFACE_API bool is_blank_at(double local_left, double local_top) const override;
            ENGINE_INTERFACE_API virtual int64_t get_selected_index() const;
            ENGINE_INTERFACE_API virtual void set_selected_index(int64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_row_height() const;
            ENGINE_INTERFACE_API virtual void set_row_height(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_header_height() const;
            ENGINE_INTERFACE_API virtual void set_header_height(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_visible_row_count() const;
            ENGINE_INTERFACE_API virtual bool get_vertical_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual bool get_horizontal_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual void set_column_width(uint64_t column, uint64_t value);
            ENGINE_INTERFACE_API virtual bool begin_scrollbar_drag(double local_left, double local_top);
            ENGINE_INTERFACE_API virtual void update_scrollbar_drag(double local_left, double local_top);
            ENGINE_INTERFACE_API virtual void end_scrollbar_drag();
            ENGINE_INTERFACE_API virtual bool get_read_only() const;
            ENGINE_INTERFACE_API virtual void set_read_only(bool value);
            ENGINE_INTERFACE_API virtual bool get_editing() const;
            ENGINE_INTERFACE_API virtual std::optional<grid_cell_t> get_edit_cell() const;
            ENGINE_INTERFACE_API virtual const std::u32string &get_edit_text() const;
            ENGINE_INTERFACE_API virtual void set_edit_text(const std::u32string &value);
            ENGINE_INTERFACE_API virtual const std::u32string &get_edit_error() const;
            ENGINE_INTERFACE_API virtual bool begin_edit(uint64_t row, uint64_t column);
            ENGINE_INTERFACE_API virtual bool commit_edit();
            ENGINE_INTERFACE_API virtual bool commit_edit(const grid_value_t &value);
            ENGINE_INTERFACE_API virtual void cancel_edit();

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"selection_mode", &grid::get_selection_mode, &grid::set_selection_mode);
                callback(U"multi_select", &grid::get_multi_select, &grid::set_multi_select);
                callback(U"row_height", &grid::get_row_height, &grid::set_row_height);
                callback(U"header_height", &grid::get_header_height, &grid::set_header_height);
                callback(U"read_only", &grid::get_read_only, &grid::set_read_only);
                callback(U"selected_index", &grid::get_selected_index, &grid::set_selected_index);
                callback(U"scroll_offset", &grid::get_scroll_offset, &grid::set_scroll_offset);
                callback(U"horizontal_scroll_offset", &grid::get_horizontal_scroll_offset, &grid::set_horizontal_scroll_offset);
                callback(U"text", &grid::get_edit_text, nullptr);
            }
    };
}