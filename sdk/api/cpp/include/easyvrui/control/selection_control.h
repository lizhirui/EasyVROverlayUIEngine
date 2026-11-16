#pragma once

#include "text_control.h"

namespace easyvrui
{
    class selection_control : public text_control
    {
        private:
            bool clear_selection_on_blank_click = false;

        protected:
            ENGINE_INTERFACE_API selection_control(const std::u32string &name, const std::u32string &type);

        public:
            event_container<event_data_t &> on_clear_selection_on_blank_click_changed;

            ENGINE_INTERFACE_API virtual bool get_clear_selection_on_blank_click() const;
            ENGINE_INTERFACE_API virtual void set_clear_selection_on_blank_click(bool value);
            ENGINE_INTERFACE_API virtual bool is_blank_at(double local_left, double local_top) const;
            ENGINE_INTERFACE_API virtual void clear_selection() = 0;
    };
}