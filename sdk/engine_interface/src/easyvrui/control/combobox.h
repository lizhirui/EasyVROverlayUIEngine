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

    class combobox : public item_control
    {
        private:
            u32string text;
            bool editable = false;
            bool expanded = false;
            bool dropdown_button_pressed = false;
            std::unique_ptr<text_editor> editor;
            friend class ui_runtime;

        protected:
            ENGINE_INTERFACE_API void refresh_item_list() override;
            ENGINE_INTERFACE_API void handle_item_list_changed(const vector<u32string> &previous) override;
            ENGINE_INTERFACE_API text_editor *get_editor() override;
            ENGINE_INTERFACE_API const text_editor *get_editor() const override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_data_t &> on_editable_changed;
            event_container<event_data_t &> on_text_changed;
            event_container<event_data_t &> &on_text_input;

            ENGINE_INTERFACE_API explicit combobox(const u32string &name);
            ENGINE_INTERFACE_API ~combobox() override;
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
            ENGINE_INTERFACE_API virtual bool get_editable() const;
            ENGINE_INTERFACE_API virtual void set_editable(bool value);
            ENGINE_INTERFACE_API virtual void open_dropdown();
            ENGINE_INTERFACE_API virtual void close_dropdown();
            ENGINE_INTERFACE_API virtual bool get_is_dropdown_open() const;
            ENGINE_INTERFACE_API void set_selected_index(int64_t value) override;
    };
}