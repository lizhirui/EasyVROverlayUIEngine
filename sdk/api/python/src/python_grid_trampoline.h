#pragma once

#include "python_grid_binding.h"
#include "python_grid_hook.h"
#include "python_selection_trampoline.h"
#include "python_render_context.h"
#include "python_error.h"
#include "drawing_image.h"
#include "easyvrui/control/grid.h"
#include <pybind11/functional.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

template <typename base_type>
class python_grid_trampoline : public python_selection_trampoline<base_type>, public python_grid_hook
{
    private:
        mutable std::vector<easyvrui::grid_column_t> column_list_cache;
        mutable std::vector<easyvrui::grid_cell_t> selected_cell_list_cache;
        mutable std::u32string edit_text_cache;
        mutable std::u32string edit_error_cache;

    protected:
        void refresh_layout() override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, refresh_layout);
        }

        void notify_selection_changed(const std::vector<easyvrui::grid_cell_t> &previous, int64_t previous_index) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, notify_selection_changed, previous, previous_index);
        }

        uint64_t get_scroll_offset() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_scroll_offset);
        }

        void set_scroll_offset(uint64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_scroll_offset, value);
        }

        uint64_t get_horizontal_scroll_offset() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_horizontal_scroll_offset);
        }

        void set_horizontal_scroll_offset(uint64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_horizontal_scroll_offset, value);
        }

        uint64_t get_maximum_scroll_offset() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_maximum_scroll_offset);
        }

        uint64_t get_maximum_horizontal_scroll_offset() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_maximum_horizontal_scroll_offset);
        }

        void set_horizontal_scrollbar_enabled(bool value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_horizontal_scrollbar_enabled, value);
        }

        void remap_row_selection(uint64_t row_count, const std::function<std::optional<uint64_t>(uint64_t)> &mapper) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, remap_row_selection, row_count, mapper);
        }

        std::shared_ptr<const drawing_image> get_row_icon(uint64_t row) const override
        {
            using return_type = std::shared_ptr<const drawing_image>;
            PYBIND11_OVERRIDE(return_type, base_type, get_row_icon, row);
        }

        easyvrui::grid_value_t read_cell_value(uint64_t row, uint64_t column) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "read_cell_value");
            const auto &callback = python_override_guard.get_callback();
            return callback ? python_grid_binding::get_value(callback(row, column)) : base_type::read_cell_value(row, column);
        }

        bool write_cell_value(uint64_t row, uint64_t column, const easyvrui::grid_value_t &value, std::u32string &error) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "write_cell_value");
            const auto &callback = python_override_guard.get_callback();
            return callback ? python_grid_binding::get_write_result(callback(row, column, pybind11::cast(value)), error) : base_type::write_cell_value(row, column, value, error);
        }

        bool get_cell_value_choice_list(uint64_t row, uint64_t column, std::vector<easyvrui::grid_value_t> &choice_list) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_cell_value_choice_list");
            const auto &callback = python_override_guard.get_callback();

            if(!callback)
            {
                return base_type::get_cell_value_choice_list(row, column, choice_list);
            }

            auto result = callback(row, column);

            if(result.is_none())
            {
                return false;
            }

            std::vector<easyvrui::grid_value_t> value_list;

            for(auto value : result)
            {
                value_list.push_back(python_grid_binding::get_value(value));
            }

            choice_list = std::move(value_list);
            return true;
        }

        void render_cell(easyvrui::render_context &context, const easyvrui::grid_cell_render_t &cell) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "render_cell");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                python_grid_binding::invoke_renderer(callback, context, *this, cell);
            }
            else
            {
                base_type::render_cell(context, cell);
            }
        }

    public:
        explicit python_grid_trampoline(const std::u32string &name) : python_selection_trampoline<base_type>(name)
        {
        }

        const std::vector<easyvrui::grid_column_t> &get_column_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_column_list");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                column_list_cache = callback().template cast<std::vector<easyvrui::grid_column_t>>();
                return column_list_cache;
            }

            return base_type::get_column_list();
        }

        void set_column_list(std::vector<easyvrui::grid_column_t> value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_column_list");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                callback(std::move(value));
            }
            else
            {
                easyvrui::grid::set_column_list(std::move(value));
            }
        }

        uint64_t get_row_count() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_row_count);
        }

        void set_row_count(uint64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_row_count, value);
        }

        void set_cell_value(uint64_t row, uint64_t column, easyvrui::grid_value_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_cell_value, row, column, value);
        }

        void refresh_data() override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, refresh_data);
        }

        std::optional<easyvrui::grid_cell_t> get_cell_at(double local_left, double local_top) const override
        {
            using return_type = std::optional<easyvrui::grid_cell_t>;
            PYBIND11_OVERRIDE(return_type, base_type, get_cell_at, local_left, local_top);
        }

        easyvrui::render_rectangle_t get_cell_rectangle(uint64_t row, uint64_t column) const override
        {
            using return_type = easyvrui::render_rectangle_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_cell_rectangle, row, column);
        }

        easyvrui::grid_selection_mode_t get_selection_mode() const override
        {
            using return_type = easyvrui::grid_selection_mode_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_selection_mode);
        }

        void set_selection_mode(easyvrui::grid_selection_mode_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_selection_mode, value);
        }

        bool get_multi_select() const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_multi_select);
        }

        void set_multi_select(bool value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_multi_select, value);
        }

        const std::vector<easyvrui::grid_cell_t> &get_selected_cell_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selected_cell_list");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                selected_cell_list_cache = callback().template cast<std::vector<easyvrui::grid_cell_t>>();
                return selected_cell_list_cache;
            }

            return base_type::get_selected_cell_list();
        }

        bool get_cell_selected(uint64_t row, uint64_t column) const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_cell_selected, row, column);
        }

        void select_cell(uint64_t row, uint64_t column, bool extend, bool toggle) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, select_cell, row, column, extend, toggle);
        }

        int64_t get_selected_index() const override
        {
            using return_type = int64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_selected_index);
        }

        void set_selected_index(int64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_selected_index, value);
        }

        uint64_t get_row_height() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_row_height);
        }

        void set_row_height(uint64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_row_height, value);
        }

        uint64_t get_header_height() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_header_height);
        }

        void set_header_height(uint64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_header_height, value);
        }

        uint64_t get_visible_row_count() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_visible_row_count);
        }

        bool get_vertical_scrollbar_visible() const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_vertical_scrollbar_visible);
        }

        bool get_horizontal_scrollbar_visible() const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_horizontal_scrollbar_visible);
        }

        void set_column_width(uint64_t column, uint64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_column_width, column, value);
        }

        bool begin_scrollbar_drag(double local_left, double local_top) override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, begin_scrollbar_drag, local_left, local_top);
        }

        void update_scrollbar_drag(double local_left, double local_top) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, update_scrollbar_drag, local_left, local_top);
        }

        void end_scrollbar_drag() override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, end_scrollbar_drag);
        }

        bool get_read_only() const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_read_only);
        }

        void set_read_only(bool value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_read_only, value);
        }

        bool get_editing() const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_editing);
        }

        std::optional<easyvrui::grid_cell_t> get_edit_cell() const override
        {
            using return_type = std::optional<easyvrui::grid_cell_t>;
            PYBIND11_OVERRIDE(return_type, base_type, get_edit_cell);
        }

        const std::u32string &get_edit_text() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_edit_text");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                edit_text_cache = callback().template cast<std::u32string>();
                return edit_text_cache;
            }

            return base_type::get_edit_text();
        }

        void set_edit_text(const std::u32string &value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_edit_text, value);
        }

        const std::u32string &get_edit_error() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_edit_error");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                edit_error_cache = callback().template cast<std::u32string>();
                return edit_error_cache;
            }

            return base_type::get_edit_error();
        }

        bool begin_edit(uint64_t row, uint64_t column) override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, begin_edit, row, column);
        }

        bool commit_edit() override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, commit_edit);
        }

        bool commit_edit(const easyvrui::grid_value_t &value) override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, commit_edit, value);
        }

        void cancel_edit() override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, cancel_edit);
        }

        void set_visible(bool value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_visible, value);
        }

        void set_enabled(bool value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_enabled, value);
        }

        void scroll_into_view(uint64_t index) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, scroll_into_view, index);
        }

        easyvrui::view_state capture_view_state() const override
        {
            using return_type = easyvrui::view_state;
            PYBIND11_OVERRIDE(return_type, base_type, capture_view_state);
        }

        void restore_view_state(const easyvrui::view_state &value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, restore_view_state, value);
        }

        uint64_t get_first_visible_index() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_first_visible_index);
        }

        easyvrui::grid_value_t get_cell_value(uint64_t row, uint64_t column) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_cell_value");
            const auto &callback = python_override_guard.get_callback();
            return callback ? python_grid_binding::get_value(callback(row, column)) : base_type::get_cell_value(row, column);
        }

        void set_data_provider(uint64_t count, typename easyvrui::grid::value_provider_t reader, typename easyvrui::grid::value_writer_t writer) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_data_provider");
            const auto &callback = python_override_guard.get_callback();

            if(!callback)
            {
                base_type::set_data_provider(count, std::move(reader), std::move(writer));
                return;
            }

            pybind11::object read_callback = pybind11::none();
            pybind11::object write_callback = pybind11::none();

            if(reader)
            {
                read_callback = pybind11::cpp_function([reader](uint64_t row, uint64_t column)
                {
                    return reader(row, column);
                });
            }

            if(writer)
            {
                write_callback = pybind11::cpp_function([writer](uint64_t row, uint64_t column, pybind11::handle value)
                {
                    std::u32string error;
                    bool accepted = writer(row, column, python_grid_binding::get_value(value), error);
                    return pybind11::make_tuple(accepted, error);
                });
            }

            callback(count, read_callback, write_callback);
        }

        void set_cell_renderer(typename easyvrui::grid::cell_renderer_t renderer) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_cell_renderer");
            const auto &callback = python_override_guard.get_callback();

            if(!callback)
            {
                base_type::set_cell_renderer(std::move(renderer));
                return;
            }

            pybind11::object render_callback = pybind11::none();

            if(renderer)
            {
                auto owner = this->weak_from_this();

                render_callback = pybind11::cpp_function([renderer, owner](python_render_context &context, const easyvrui::grid_cell_render_t &cell)
                {
                    auto retained = std::dynamic_pointer_cast<easyvrui::control>(owner.lock());

                    if(!retained || retained->get_disposed())
                    {
                        python_error::raise_error(pybind11::handle(PyExc_RuntimeError), "object_disposed");
                    }

                    renderer(context.get_native_context(*retained), cell);
                });
            }

            callback(render_callback);
        }

        void set_edit_validator(typename easyvrui::grid::edit_validator_t validator) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_edit_validator");
            const auto &callback = python_override_guard.get_callback();

            if(!callback)
            {
                base_type::set_edit_validator(std::move(validator));
                return;
            }

            pybind11::object validate_callback = pybind11::none();

            if(validator)
            {
                validate_callback = pybind11::cpp_function([validator](easyvrui::grid_cell_t cell, pybind11::handle value)
                {
                    std::u32string error;
                    bool accepted = validator(cell, python_grid_binding::get_value(value), error);
                    return pybind11::make_tuple(accepted, error);
                });
            }

            callback(validate_callback);
        }

        easyvrui::grid_value_t read_cell_value_base(uint64_t row, uint64_t column) const override
        {
            return base_type::read_cell_value(row, column);
        }

        bool write_cell_value_base(uint64_t row, uint64_t column, const easyvrui::grid_value_t &value, std::u32string &error) override
        {
            return base_type::write_cell_value(row, column, value, error);
        }

        std::optional<std::vector<easyvrui::grid_value_t>> get_cell_value_choice_list_base(uint64_t row, uint64_t column) const override
        {
            std::vector<easyvrui::grid_value_t> choice_list;

            if(!base_type::get_cell_value_choice_list(row, column, choice_list))
            {
                return std::nullopt;
            }

            return choice_list;
        }

        std::shared_ptr<const drawing_image> get_row_icon_base(uint64_t row) const override
        {
            return base_type::get_row_icon(row);
        }

        void render_cell_base(python_render_context &context, const easyvrui::grid_cell_render_t &cell) const override
        {
            base_type::render_cell(context.get_native_context(*this), cell);
        }

        void call_base_notify_selection_changed(const std::vector<easyvrui::grid_cell_t> &previous, int64_t previous_index)
        {
            base_type::notify_selection_changed(previous, previous_index);
        }

        uint64_t call_base_get_scroll_offset() const
        {
            return base_type::get_scroll_offset();
        }

        void call_base_set_scroll_offset(uint64_t value)
        {
            base_type::set_scroll_offset(value);
        }

        uint64_t call_base_get_horizontal_scroll_offset() const
        {
            return base_type::get_horizontal_scroll_offset();
        }

        void call_base_set_horizontal_scroll_offset(uint64_t value)
        {
            base_type::set_horizontal_scroll_offset(value);
        }

        uint64_t call_base_get_maximum_scroll_offset() const
        {
            return base_type::get_maximum_scroll_offset();
        }

        uint64_t call_base_get_maximum_horizontal_scroll_offset() const
        {
            return base_type::get_maximum_horizontal_scroll_offset();
        }

        void call_base_set_horizontal_scrollbar_enabled(bool value)
        {
            base_type::set_horizontal_scrollbar_enabled(value);
        }

        void call_base_remap_row_selection(uint64_t row_count, const std::function<std::optional<uint64_t>(uint64_t)> &mapper)
        {
            base_type::remap_row_selection(row_count, mapper);
        }
};