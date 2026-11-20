#pragma once

#include "engine_interface_api.h"
#include "control_base.h"
#include "easyvrui/common/value.h"
#include "render/render_style.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace easyvrui
{
    class window;
    using std::u32string;
    class render_context;

    class control : public control_base
    {
        private:
            friend class control_access;
            friend class command_renderer;
            friend class ui_runtime;
            friend class text_editor;
            friend class render_context;
            u32string tooltip_text;

            void cancel_interaction();

        protected:
            rectangle_t rect;
            uint32_t background_color = render_style::CONTROL_BACKGROUND_COLOR;
            bool visible = true;
            bool enabled = true;
            uint64_t tab_index = 0u;
            size_t focus_target_index = 0u;

            ENGINE_INTERFACE_API virtual void cancel_pointer_capture(const u32string &hand);
            ENGINE_INTERFACE_API virtual size_t get_focus_target_count() const;
            ENGINE_INTERFACE_API virtual size_t get_focus_target_index() const;
            ENGINE_INTERFACE_API virtual void set_focus_target_index(size_t value);
            ENGINE_INTERFACE_API control(const u32string &name, const u32string &type);
            ENGINE_INTERFACE_API void notify_viewport_changed();
            ENGINE_INTERFACE_API virtual void refresh_layout();
            ENGINE_INTERFACE_API virtual rectangle_t get_input_rectangle() const;
            ENGINE_INTERFACE_API virtual double get_content_top() const;
            ENGINE_INTERFACE_API virtual void render(render_context &context) const;
            ENGINE_INTERFACE_API virtual void render_overlay(render_context &context) const;

        public:
            event_container<event_args_t> on_tooltip_text_changed;
            event_container<event_args_t> on_background_color_changed;
            event_container<event_args_t> on_visible_changed;
            event_container<event_args_t> on_enabled_changed;
            event_container<event_args_t> on_tab_index_changed;
            event_container<event_args_t> on_moved;
            event_container<event_args_t> on_size_changed;
            event_container<pointer_event_args_t> on_pointer_enter;
            event_container<pointer_event_args_t> on_pointer_leave;
            event_container<pointer_event_args_t> on_pointer_move;
            event_container<pointer_event_args_t> on_pointer_down;
            event_container<pointer_event_args_t> on_pointer_up;
            event_container<event_args_t> on_click;
            event_container<scroll_event_args_t> on_scroll;
            event_container<event_args_t> on_viewport_changed;
            event_container<event_args_t> on_focus_in;
            event_container<event_args_t> on_focus_out;
            event_container<key_event_args_t> on_key_down;
            event_container<key_event_args_t> on_key_up;

            ENGINE_INTERFACE_API explicit control(const u32string &name);
            ENGINE_INTERFACE_API virtual bool is_focusable() const;
            ENGINE_INTERFACE_API virtual const rectangle_t &get_rect() const;
            ENGINE_INTERFACE_API virtual void set_rect(const rectangle_t &value);
            ENGINE_INTERFACE_API virtual uint32_t get_background_color() const;
            ENGINE_INTERFACE_API virtual void set_background_color(uint32_t value);
            ENGINE_INTERFACE_API virtual bool get_visible() const;
            ENGINE_INTERFACE_API virtual const std::u32string &get_tooltip_text() const;
            ENGINE_INTERFACE_API virtual void set_tooltip_text(const std::u32string &value);
            ENGINE_INTERFACE_API virtual void set_visible(bool value);
            ENGINE_INTERFACE_API virtual bool get_enabled() const;
            ENGINE_INTERFACE_API virtual void set_enabled(bool value);
            ENGINE_INTERFACE_API virtual uint64_t get_tab_index() const;
            ENGINE_INTERFACE_API virtual void set_tab_index(uint64_t value);
            ENGINE_INTERFACE_API ~control() override;
            ENGINE_INTERFACE_API virtual void show();
            ENGINE_INTERFACE_API virtual void hide();
            ENGINE_INTERFACE_API virtual void focus();
            ENGINE_INTERFACE_API virtual void activate();
            ENGINE_INTERFACE_API virtual rectangle_t get_absolute_rectangle() const;
            ENGINE_INTERFACE_API virtual bool get_focused() const;
            ENGINE_INTERFACE_API virtual std::shared_ptr<window> get_owning_window() const;
    };
}