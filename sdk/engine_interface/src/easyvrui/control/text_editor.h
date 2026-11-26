#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "text_layout.h"
#include "render/render_context.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    class text_editor
    {
        private:
            friend class grid;
            friend class numericupdown;
            friend class combobox;
            friend class textbox;
            friend class ui_runtime;
            friend class control_access;

            struct edit_record_t
            {
                u32string removed;
                u32string inserted;
                uint64_t position = 0u;
                uint64_t before_anchor = 0u;
                uint64_t before_active = 0u;
                uint64_t after_anchor = 0u;
                uint64_t after_active = 0u;
            };

            struct scrollbar_geometry_t
            {
                render_rectangle_t track;
                render_rectangle_t thumb;
                double maximum = 0.0;
            };

            text_control &owner;
            std::function<const u32string &()> text_getter;
            std::function<void(const u32string &)> text_setter;
            uint64_t selection_anchor = 0u;
            uint64_t selection_active = 0u;
            uint64_t max_length = 0u;
            bool read_only = false;
            bool selectable = true;
            double trailing_width = 0.0;
            bool align_text = false;
            horizontal_alignment_t horizontal_alignment = horizontal_alignment_t::left;
            vertical_alignment_t vertical_alignment = vertical_alignment_t::center;
            bool caret_at_wrapped_end = false;
            bool multiline = false;
            bool horizontal_scrollbar_visible = false;
            bool vertical_scrollbar_visible = false;
            std::optional<render_rectangle_t> viewport_override;
            std::function<double(const u32string &, const font_t &)> measure_handler;
            std::function<uint64_t(const u32string &, const font_t &, double)> hit_test_handler;
            mutable render_context *measure_context = nullptr;
            mutable std::vector<text_line_t> line_list;
            mutable font_t layout_font;
            mutable double layout_width = 0.0;
            mutable double layout_height = 0.0;
            mutable bool layout_dirty = true;
            mutable double content_width = 0.0;
            mutable double scroll_x = 0.0;
            mutable double scroll_y = 0.0;
            mutable bool caret_visibility_pending = true;
            mutable std::vector<uint64_t> boundary_list;
            mutable bool boundary_dirty = true;
            bool edit_active = false;
            std::vector<edit_record_t> undo_list;
            std::vector<edit_record_t> redo_list;
            bool vertical_navigation_active = false;
            double preferred_caret_x = 0.0;
            bool scrollbar_drag_active = false;
            bool scrollbar_drag_vertical = false;
            double scrollbar_drag_offset = 0.0;

            double measure_text(const u32string &value) const;
            void replace_text(const u32string &value);
            bool restore_edit(bool forward);
            const std::vector<uint64_t> &get_boundary_list() const;
            void update_edited_boundary_list(size_t start, const u32string &value);
            bool get_wrap_enabled() const;
            void update_layout() const;
            double get_caret_offset(const text_line_t &line, size_t position) const;
            double get_line_left(size_t line, double viewport_width) const;
            double get_block_top(double viewport_height) const;
            rectangle_t get_input_rectangle() const;
            render_rectangle_t get_text_viewport() const;
            size_t get_line_index(uint64_t position) const;
            size_t get_caret_line() const;
            bool is_wrapped_line_end(size_t line, uint64_t position) const;
            std::pair<uint64_t, bool> get_text_hit(double local_x, double local_y) const;
            void apply_selection(uint64_t anchor, uint64_t active, bool at_wrapped_end);
            uint64_t get_line_text_index(size_t line, double x) const;
            void clamp_scroll() const;
            void ensure_caret_visible() const;
            scrollbar_geometry_t get_scrollbar_geometry(bool vertical) const;
            static bool contains_point(const render_rectangle_t &rectangle, double x, double y);
            void render_scrollbar(render_context &context, const render_rectangle_t &origin, bool vertical) const;

        protected:
            ENGINE_INTERFACE_API virtual uint64_t get_selection_anchor() const;
            ENGINE_INTERFACE_API virtual uint64_t get_selection_active() const;
            ENGINE_INTERFACE_API virtual double get_scroll_x() const;
            ENGINE_INTERFACE_API virtual double get_scroll_y() const;
            ENGINE_INTERFACE_API virtual double get_maximum_scroll_x() const;
            ENGINE_INTERFACE_API virtual double get_maximum_scroll_y() const;

        public:
            event_container<text_input_event_args_t> on_text_input;
            event_container<event_args_t> on_selection_changed;

            ENGINE_INTERFACE_API text_editor(text_control &owner, std::function<const u32string &()> text_getter, std::function<void(const u32string &)> text_setter, double trailing_width = 0.0);
            ENGINE_INTERFACE_API virtual ~text_editor();
            text_editor(const text_editor &) = delete;
            text_editor &operator=(const text_editor &) = delete;
            ENGINE_INTERFACE_API virtual text_control &get_owner() const;
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
            ENGINE_INTERFACE_API virtual bool get_read_only() const;
            ENGINE_INTERFACE_API virtual void set_read_only(bool value);
            ENGINE_INTERFACE_API virtual bool get_selectable() const;
            ENGINE_INTERFACE_API virtual void set_selectable(bool value);
            ENGINE_INTERFACE_API virtual uint64_t get_max_length() const;
            ENGINE_INTERFACE_API virtual void set_max_length(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_selection_start() const;
            ENGINE_INTERFACE_API virtual uint64_t get_selection_length() const;
            ENGINE_INTERFACE_API virtual uint64_t get_previous_boundary(uint64_t position) const;
            ENGINE_INTERFACE_API virtual uint64_t get_next_boundary(uint64_t position) const;
            ENGINE_INTERFACE_API virtual void set_selection(uint64_t anchor, uint64_t active);
            ENGINE_INTERFACE_API virtual void set_selection_start(uint64_t value);
            ENGINE_INTERFACE_API virtual void set_selection_length(uint64_t value);
            ENGINE_INTERFACE_API virtual u32string get_selected_text() const;
            void set_selected_text(const u32string &value);
            ENGINE_INTERFACE_API virtual void select(uint64_t start, uint64_t length = 0u);
            ENGINE_INTERFACE_API virtual void replace_selected_text(const u32string &value);
            ENGINE_INTERFACE_API virtual void replace_selection(const u32string &value);
            bool get_can_undo() const;
            bool get_can_redo() const;
            ENGINE_INTERFACE_API virtual bool undo();
            ENGINE_INTERFACE_API virtual bool redo();
            ENGINE_INTERFACE_API virtual double get_trailing_width() const;
            ENGINE_INTERFACE_API virtual double get_line_height() const;
            ENGINE_INTERFACE_API virtual bool get_multiline() const;
            ENGINE_INTERFACE_API virtual void set_multiline(bool value);
            ENGINE_INTERFACE_API virtual void set_viewport_override(std::optional<render_rectangle_t> value);
            ENGINE_INTERFACE_API virtual bool get_horizontal_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_scrollbar_visible(bool value);
            ENGINE_INTERFACE_API virtual bool get_vertical_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual void set_vertical_scrollbar_visible(bool value);
            ENGINE_INTERFACE_API virtual void set_measure_handler(std::function<double(const u32string &, const font_t &)> handler);
            ENGINE_INTERFACE_API virtual void set_hit_test_handler(std::function<uint64_t(const u32string &, const font_t &, double)> handler);
            ENGINE_INTERFACE_API virtual void scroll_by(double x, double y);
            ENGINE_INTERFACE_API virtual uint64_t get_text_index(double local_x, double local_y) const;
            ENGINE_INTERFACE_API virtual bool is_scrollbar_at(double local_x, double local_y) const;
            ENGINE_INTERFACE_API virtual bool begin_scrollbar_drag(double local_x, double local_y);
            ENGINE_INTERFACE_API virtual void update_scrollbar_drag(double local_x, double local_y);
            ENGINE_INTERFACE_API virtual void end_scrollbar_drag();
            ENGINE_INTERFACE_API virtual void move_vertical_selection(int32_t delta, bool extend);
            ENGINE_INTERFACE_API virtual void move_selection_line_boundary(bool end, bool extend);
            ENGINE_INTERFACE_API virtual u32string normalize_text(const u32string &value) const;
            ENGINE_INTERFACE_API virtual void clamp_selection();
            void invalidate_text_layout();
            ENGINE_INTERFACE_API virtual void render_text(render_context &context, const render_rectangle_t &inside, uint32_t foreground) const;
    };
}