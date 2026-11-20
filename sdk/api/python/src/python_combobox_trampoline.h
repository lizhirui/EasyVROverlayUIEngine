#pragma once

#include "python_item_control_trampoline.h"
#include "easyvrui/control/combobox.h"
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <string>
#include <vector>

template <typename base_type>
class python_combobox_trampoline : public python_item_control_trampoline<base_type>
{
    private:
        mutable std::u32string text_cache;

    protected:
        void refresh_item_list() override
        {
            PYBIND11_OVERRIDE(void, base_type, refresh_item_list);
        }

        void handle_item_list_changed(const std::vector<std::u32string> &previous) override
        {
            PYBIND11_OVERRIDE(void, base_type, handle_item_list_changed, previous);
        }

    public:
        explicit python_combobox_trampoline(const std::u32string &name) : python_item_control_trampoline<base_type>(name)
        {
        }

        const std::u32string &get_text() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_text");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                text_cache = callback().template cast<std::u32string>();
                return text_cache;
            }

            return base_type::get_text();
        }

        void set_text(const std::u32string &value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_text, value);
        }

        easyvrui::combobox_dropdown_style_t get_dropdown_style() const override
        {
            PYBIND11_OVERRIDE(easyvrui::combobox_dropdown_style_t, base_type, get_dropdown_style);
        }

        void set_dropdown_style(easyvrui::combobox_dropdown_style_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_dropdown_style, value);
        }

        void set_dropped_down(bool value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_dropped_down, value);
        }

        bool get_dropped_down() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_dropped_down);
        }

        void set_selected_index(int64_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_selected_index, value);
        }

        void call_base_refresh_item_list()
        {
            base_type::refresh_item_list();
        }

        void call_base_handle_item_list_changed(const std::vector<std::u32string> &previous)
        {
            base_type::handle_item_list_changed(previous);
        }
};