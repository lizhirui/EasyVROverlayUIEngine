#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "render/render_context.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace easyvr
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
            static constexpr double COMPOSITION_UNDERLINE_OFFSET = 2.0;
            static constexpr double COMPOSITION_UNDERLINE_THICKNESS = 1.0;
            static constexpr size_t CANDIDATE_VISIBLE_ROW_COUNT = 8u;
            static constexpr double CANDIDATE_MINIMUM_ROW_HEIGHT = 24.0;
            static constexpr double CANDIDATE_FONT_PADDING = 8.0;
            static constexpr double CANDIDATE_MINIMUM_WIDTH = 180.0;

            struct line_layout_t
            {
                size_t start = 0u;
                size_t end = 0u;
                double width = 0.0;
            };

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
            u32string composition;
            std::vector<u32string> candidate_list;
            uint64_t candidate_index = 0u;
            uint64_t selection_anchor = 0u;
            uint64_t selection_active = 0u;
            uint64_t max_length = 0u;
            bool read_only = false;
            bool selectable = true;
            double trailing_width = 0.0;
            bool multiline = false;
            bool horizontal_scrollbar_visible = false;
            bool vertical_scrollbar_visible = false;
            std::optional<render_rectangle_t> viewport_override;
            std::function<double(const u32string &, const font_t &)> measure_handler;
            std::function<uint64_t(const u32string &, const font_t &, double)> hit_test_handler;
            mutable render_context *measure_context = nullptr;
            mutable std::vector<line_layout_t> line_list;
            mutable font_t layout_font;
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
            bool restore_edit(bool forward);
            const std::vector<uint64_t> &get_boundary_list() const;
            void update_edited_boundary_list(size_t start, const u32string &value);
            void update_layout() const;
            render_rectangle_t get_text_viewport() const;
            size_t get_line_index(uint64_t position) const;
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
            event_container<event_data_t &> on_text_input;
            event_container<event_data_t &> on_selection_changed;
            event_container<event_data_t &> on_composition_changed;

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
            ENGINE_INTERFACE_API virtual void select(uint64_t start, uint64_t length = 0u);
            ENGINE_INTERFACE_API virtual void replace_selected_text(const u32string &value);
            ENGINE_INTERFACE_API virtual void replace_selection(const u32string &value);
            ENGINE_INTERFACE_API virtual bool undo();
            ENGINE_INTERFACE_API virtual bool redo();
            ENGINE_INTERFACE_API virtual const u32string &get_composition() const;
            ENGINE_INTERFACE_API virtual void set_composition(const u32string &value, const std::vector<u32string> &value_list = {}, uint64_t index = 0u);
            ENGINE_INTERFACE_API virtual const std::vector<u32string> &get_candidate_list() const;
            ENGINE_INTERFACE_API virtual uint64_t get_candidate_index() const;
            ENGINE_INTERFACE_API virtual void set_candidate_index(uint64_t value);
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
            ENGINE_INTERFACE_API virtual void render_text(render_context &context, const render_rectangle_t &inside, uint32_t foreground) const;
            ENGINE_INTERFACE_API virtual void render_candidate_list(render_context &context) const;
    };
}