#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "event/event_container.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    using std::u32string;
    class text_editor;

    class textbox : public text_control
    {
        private:
            friend class control_access;
            friend class ui_runtime;
            u32string text;
            std::unique_ptr<text_editor> editor;

        protected:
            ENGINE_INTERFACE_API virtual uint64_t get_selection_anchor() const;
            ENGINE_INTERFACE_API virtual uint64_t get_selection_active() const;
            ENGINE_INTERFACE_API virtual void set_selection(uint64_t anchor, uint64_t active);
            ENGINE_INTERFACE_API text_editor *get_editor() override;
            ENGINE_INTERFACE_API const text_editor *get_editor() const override;
            ENGINE_INTERFACE_API rectangle_t get_input_rectangle() const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_text_changed;
            event_container<event_args_t> on_horizontal_alignment_changed;
            event_container<event_args_t> on_vertical_alignment_changed;
            event_container<event_args_t> on_read_only_changed;
            event_container<event_args_t> on_selectable_changed;
            event_container<event_args_t> on_selection_changed;
            event_container<event_args_t> on_max_length_changed;
            event_container<event_args_t> on_multiline_changed;
            event_container<event_args_t> on_horizontal_scrollbar_visible_changed;
            event_container<event_args_t> on_vertical_scrollbar_visible_changed;
            event_container<text_input_event_args_t> &on_text_input;

            ENGINE_INTERFACE_API explicit textbox(const u32string &name);
            ENGINE_INTERFACE_API ~textbox() override;
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
            ENGINE_INTERFACE_API virtual horizontal_alignment_t get_horizontal_alignment() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_alignment(horizontal_alignment_t value);
            ENGINE_INTERFACE_API virtual vertical_alignment_t get_vertical_alignment() const;
            ENGINE_INTERFACE_API virtual void set_vertical_alignment(vertical_alignment_t value);
            ENGINE_INTERFACE_API virtual bool get_read_only() const;
            ENGINE_INTERFACE_API virtual void set_read_only(bool value);
            ENGINE_INTERFACE_API virtual bool get_selectable() const;
            ENGINE_INTERFACE_API virtual void set_selectable(bool value);
            ENGINE_INTERFACE_API virtual bool get_multiline() const;
            ENGINE_INTERFACE_API virtual void set_multiline(bool value);
            ENGINE_INTERFACE_API virtual bool get_horizontal_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_scrollbar_visible(bool value);
            ENGINE_INTERFACE_API virtual bool get_vertical_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual void set_vertical_scrollbar_visible(bool value);
            ENGINE_INTERFACE_API virtual uint64_t get_selection_start() const;
            ENGINE_INTERFACE_API virtual uint64_t get_selection_length() const;
            ENGINE_INTERFACE_API virtual void set_selection_start(uint64_t value);
            ENGINE_INTERFACE_API virtual void set_selection_length(uint64_t value);
            ENGINE_INTERFACE_API virtual u32string get_selected_text() const;
            ENGINE_INTERFACE_API virtual void set_selected_text(const u32string &value);
            ENGINE_INTERFACE_API virtual bool get_can_undo() const;
            ENGINE_INTERFACE_API virtual bool get_can_redo() const;
            ENGINE_INTERFACE_API virtual bool undo();
            ENGINE_INTERFACE_API virtual bool redo();
            ENGINE_INTERFACE_API virtual uint64_t get_max_length() const;
            ENGINE_INTERFACE_API virtual void set_max_length(uint64_t value);
            ENGINE_INTERFACE_API virtual void select(uint64_t start, uint64_t length = 0u);
    };
}