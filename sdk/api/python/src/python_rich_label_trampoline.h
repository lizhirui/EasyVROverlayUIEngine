#pragma once

#include "easyvrui/control/rich_label.h"
#include "python_text_control_trampoline.h"

template <typename base_type = easyvrui::rich_label>
class python_rich_label_trampoline : public python_text_control_trampoline<base_type>
{
    private:
        mutable std::vector<easyvrui::rich_text_t> rich_text_cache;

    public:
        using python_text_control_trampoline<base_type>::python_text_control_trampoline;

        const std::vector<easyvrui::rich_text_t> &get_rich_text_list() const override
        {
            auto scope = this->get_override_scope(static_cast<const base_type *>(this), "get_rich_text_list");
            const auto &callback = scope.get_callback();

            if(callback)
            {
                rich_text_cache = this->template convert_override_value<std::vector<easyvrui::rich_text_t>>(callback());
                return rich_text_cache;
            }

            return base_type::get_rich_text_list();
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

        void set_rich_text_list(const std::vector<easyvrui::rich_text_t> &value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_rich_text_list, value);
        }
};