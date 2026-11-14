#pragma once

#include "engine_interface_api.h"
#include "item_control.h"
#include "text_editor.h"
#include "event/event_container.h"
#include <cstdint>
#include <string>

namespace easyvr
{
    using std::u32string;
    class ui_runtime;

    class combobox : public item_control
    {
        private:
            u32string text;
            bool editable = false;
            bool expanded = false;
            bool dropdown_button_pressed = false;
            text_editor editor;
            friend class ui_runtime;

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void handle_item_list_changed() override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API text_editor *get_editor() override;
            ENGINE_INTERFACE_API const text_editor *get_editor() const override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_data_t &> on_editable_changed;
            event_container<event_data_t &> on_text_changed;
            event_container<event_data_t &> &on_text_input;
            event_container<event_data_t &> &on_composition_changed;

            ENGINE_INTERFACE_API explicit combobox(const u32string &name);
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
            ENGINE_INTERFACE_API virtual bool get_editable() const;
            ENGINE_INTERFACE_API virtual void set_editable(bool value);
            ENGINE_INTERFACE_API virtual void open_dropdown();
            ENGINE_INTERFACE_API virtual void close_dropdown();
            ENGINE_INTERFACE_API virtual bool get_is_dropdown_open() const;
            ENGINE_INTERFACE_API void set_selected_index(int64_t value) override;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"editable", &combobox::get_editable, &combobox::set_editable);
                callback(U"text", &combobox::get_text, &combobox::set_text);
            }
    };
}