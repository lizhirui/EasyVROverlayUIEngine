#pragma once

#include "python_text_control_trampoline.h"
#include "easyvrui/control/textbox.h"
#include <pybind11/pybind11.h>
#include <cstdint>
#include <string>

template <typename base_type>
class python_textbox_trampoline : public python_text_control_trampoline<base_type>
{
    private:
        mutable std::u32string text_cache;

    protected:
        uint64_t get_selection_anchor() const override
        {
            PYBIND11_OVERRIDE(uint64_t, base_type, get_selection_anchor);
        }

        uint64_t get_selection_active() const override
        {
            PYBIND11_OVERRIDE(uint64_t, base_type, get_selection_active);
        }

    public:
        explicit python_textbox_trampoline(const std::u32string &name) : python_text_control_trampoline<base_type>(name)
        {
        }

        bool get_can_undo() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_can_undo);
        }

        bool get_can_redo() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_can_redo);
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

        bool get_read_only() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_read_only);
        }

        void set_read_only(bool value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_read_only, value);
        }

        bool get_selectable() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_selectable);
        }

        void set_selectable(bool value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_selectable, value);
        }

        bool get_multiline() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_multiline);
        }

        void set_multiline(bool value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_multiline, value);
        }

        easyvrui::horizontal_alignment_t get_horizontal_alignment() const override
        {
            PYBIND11_OVERRIDE(easyvrui::horizontal_alignment_t, base_type, get_horizontal_alignment);
        }

        void set_horizontal_alignment(easyvrui::horizontal_alignment_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_horizontal_alignment, value);
        }

        easyvrui::vertical_alignment_t get_vertical_alignment() const override
        {
            PYBIND11_OVERRIDE(easyvrui::vertical_alignment_t, base_type, get_vertical_alignment);
        }

        void set_vertical_alignment(easyvrui::vertical_alignment_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_vertical_alignment, value);
        }

        bool get_horizontal_scrollbar_visible() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_horizontal_scrollbar_visible);
        }

        void set_horizontal_scrollbar_visible(bool value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_horizontal_scrollbar_visible, value);
        }

        bool get_vertical_scrollbar_visible() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_vertical_scrollbar_visible);
        }

        void set_vertical_scrollbar_visible(bool value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_vertical_scrollbar_visible, value);
        }

        uint64_t get_selection_start() const override
        {
            PYBIND11_OVERRIDE(uint64_t, base_type, get_selection_start);
        }

        uint64_t get_selection_length() const override
        {
            PYBIND11_OVERRIDE(uint64_t, base_type, get_selection_length);
        }

        void set_selection(uint64_t anchor, uint64_t active) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_selection, anchor, active);
        }

        void set_selection_start(uint64_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_selection_start, value);
        }

        void set_selection_length(uint64_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_selection_length, value);
        }

        std::u32string get_selected_text() const override
        {
            PYBIND11_OVERRIDE(std::u32string, base_type, get_selected_text);
        }

        void set_selected_text(const std::u32string &value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_selected_text, value);
        }

        bool undo() override
        {
            PYBIND11_OVERRIDE(bool, base_type, undo);
        }

        bool redo() override
        {
            PYBIND11_OVERRIDE(bool, base_type, redo);
        }

        uint64_t get_max_length() const override
        {
            PYBIND11_OVERRIDE(uint64_t, base_type, get_max_length);
        }

        void set_max_length(uint64_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_max_length, value);
        }

        void select(uint64_t start, uint64_t length = 0u) override
        {
            PYBIND11_OVERRIDE(void, base_type, select, start, length);
        }

        void call_base_set_selection(uint64_t anchor, uint64_t active)
        {
            base_type::set_selection(anchor, active);
        }

        uint64_t call_base_get_selection_anchor() const
        {
            return base_type::get_selection_anchor();
        }

        uint64_t call_base_get_selection_active() const
        {
            return base_type::get_selection_active();
        }
};