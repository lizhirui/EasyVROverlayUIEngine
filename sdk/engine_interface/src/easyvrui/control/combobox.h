#pragma once

#include "engine_interface_api.h"
#include "item_control.h"
#include "event/event_container.h"
#include <cstdint>
#include <memory>
#include <string>

namespace easyvrui
{
    using std::u32string;
    class ui_runtime;
    class text_editor;

    enum class combobox_dropdown_style_t
    {
        dropdown,
        dropdown_list
    };

    class combobox : public item_control
    {
        private:
            u32string text;
            combobox_dropdown_style_t dropdown_style = combobox_dropdown_style_t::dropdown_list;
            bool expanded = false;
            bool dropdown_button_pressed = false;
            std::unique_ptr<text_editor> editor;
            friend class ui_runtime;

            bool is_editable() const;
            void open_dropdown();
            void close_dropdown();

        protected:
            ENGINE_INTERFACE_API virtual uint64_t get_dropdown_width() const;
            ENGINE_INTERFACE_API virtual void accept_dropdown_item(int64_t index);
            ENGINE_INTERFACE_API uint64_t get_visible_item_count() const override;
            ENGINE_INTERFACE_API void refresh_item_list() override;
            ENGINE_INTERFACE_API void handle_item_list_changed(const vector<u32string> &previous) override;
            ENGINE_INTERFACE_API text_editor *get_editor() override;
            ENGINE_INTERFACE_API const text_editor *get_editor() const override;
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API uint32_t get_popup_background_color() const;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_args_t> on_dropdown_style_changed;
            event_container<event_args_t> on_text_changed;
            event_container<text_input_event_args_t> &on_text_input;

            ENGINE_INTERFACE_API explicit combobox(const u32string &name);
            ENGINE_INTERFACE_API ~combobox() override;
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
            ENGINE_INTERFACE_API virtual combobox_dropdown_style_t get_dropdown_style() const;
            ENGINE_INTERFACE_API virtual void set_dropdown_style(combobox_dropdown_style_t value);
            ENGINE_INTERFACE_API virtual bool get_dropped_down() const;
            ENGINE_INTERFACE_API virtual void set_dropped_down(bool value);
            ENGINE_INTERFACE_API void set_selected_index(int64_t value) override;
    };
}