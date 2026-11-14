#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "text_editor.h"
#include "event/event_container.h"
#include <cstdint>
#include <string>
#include <vector>

namespace easyvr
{
    using std::u32string;

    class textbox : public text_control
    {
        private:
            friend class control_access;
            friend class ui_runtime;
            u32string text;
            text_editor editor;

        protected:
            ENGINE_INTERFACE_API virtual uint64_t get_selection_anchor() const;
            ENGINE_INTERFACE_API virtual uint64_t get_selection_active() const;
            ENGINE_INTERFACE_API text_editor *get_editor() override;
            ENGINE_INTERFACE_API const text_editor *get_editor() const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void process_change_completed(const property_container &previous, const property_container &current) override;

        public:
            event_container<event_data_t &> on_text_changed;
            event_container<event_data_t &> on_read_only_changed;
            event_container<event_data_t &> on_selectable_changed;
            event_container<event_data_t &> on_selection_changed;
            event_container<event_data_t &> on_max_length_changed;
            event_container<event_data_t &> on_multiline_changed;
            event_container<event_data_t &> on_horizontal_scrollbar_visible_changed;
            event_container<event_data_t &> on_vertical_scrollbar_visible_changed;
            event_container<event_data_t &> &on_text_input;
            event_container<event_data_t &> &on_composition_changed;

            ENGINE_INTERFACE_API explicit textbox(const u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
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
            ENGINE_INTERFACE_API virtual void set_selection(uint64_t anchor, uint64_t active);
            ENGINE_INTERFACE_API virtual void set_selection_start(uint64_t value);
            ENGINE_INTERFACE_API virtual void set_selection_length(uint64_t value);
            ENGINE_INTERFACE_API virtual u32string get_selected_text() const;
            ENGINE_INTERFACE_API virtual void replace_selected_text(const u32string &value);
            ENGINE_INTERFACE_API virtual uint64_t get_max_length() const;
            ENGINE_INTERFACE_API virtual void set_max_length(uint64_t value);
            ENGINE_INTERFACE_API virtual void select(uint64_t start, uint64_t length = 0u);
            ENGINE_INTERFACE_API virtual void replace_selection(const u32string &text);
            ENGINE_INTERFACE_API virtual const u32string &get_composition() const;
            ENGINE_INTERFACE_API virtual void set_composition(const u32string &text, const std::vector<u32string> &candidate_list = {}, uint64_t candidate_index = 0u);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"multiline", &textbox::get_multiline, &textbox::set_multiline);
                callback(U"max_length", &textbox::get_max_length, &textbox::set_max_length);
                callback(U"text", &textbox::get_text, &textbox::set_text);
                callback(U"read_only", &textbox::get_read_only, &textbox::set_read_only);
                callback(U"selectable", &textbox::get_selectable, &textbox::set_selectable);
                callback(U"horizontal_scrollbar_visible", &textbox::get_horizontal_scrollbar_visible, &textbox::set_horizontal_scrollbar_visible);
                callback(U"vertical_scrollbar_visible", &textbox::get_vertical_scrollbar_visible, &textbox::set_vertical_scrollbar_visible);
                callback(U"selection_start", &textbox::get_selection_start, &textbox::set_selection_start);
                callback(U"selection_length", &textbox::get_selection_length, &textbox::set_selection_length);
                callback(U"selection_anchor", &textbox::get_selection_anchor, nullptr);
                callback(U"selection_active", &textbox::get_selection_active, nullptr);
                callback(U"selected_text", &textbox::get_selected_text, nullptr);
            }
    };
}