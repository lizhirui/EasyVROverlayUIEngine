#pragma once

#include "text_control.h"

namespace easyvr
{
    class selection_control : public text_control
    {
        private:
            bool clear_selection_on_blank_click = false;

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API selection_control(const std::u32string &name, const std::u32string &type);
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;

        public:
            event_container<event_data_t &> on_clear_selection_on_blank_click_changed;

            ENGINE_INTERFACE_API virtual bool get_clear_selection_on_blank_click() const;
            ENGINE_INTERFACE_API virtual void set_clear_selection_on_blank_click(bool value);
            ENGINE_INTERFACE_API virtual bool is_blank_at(double local_left, double local_top) const;
            ENGINE_INTERFACE_API virtual void clear_selection() = 0;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"clear_selection_on_blank_click", &selection_control::get_clear_selection_on_blank_click, &selection_control::set_clear_selection_on_blank_click);
            }
    };
}