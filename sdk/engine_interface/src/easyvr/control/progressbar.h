#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "event/event_container.h"
#include <cstdint>

namespace easyvr
{
    class progressbar : public control
    {
        private:
            static constexpr int64_t DEFAULT_MAXIMUM = 100;
            int64_t minimum = 0;
            int64_t maximum = DEFAULT_MAXIMUM;
            int64_t value = 0;

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_minimum_changed;
            event_container<event_data_t &> on_maximum_changed;
            event_container<event_data_t &> on_value_changed;

            ENGINE_INTERFACE_API explicit progressbar(const std::u32string &name);
            ENGINE_INTERFACE_API virtual int64_t get_minimum() const;
            ENGINE_INTERFACE_API virtual void set_minimum(int64_t next);
            ENGINE_INTERFACE_API virtual int64_t get_maximum() const;
            ENGINE_INTERFACE_API virtual void set_maximum(int64_t next);
            ENGINE_INTERFACE_API virtual int64_t get_value() const;
            ENGINE_INTERFACE_API virtual void set_value(int64_t next);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"minimum", &progressbar::get_minimum, &progressbar::set_minimum);
                callback(U"maximum", &progressbar::get_maximum, &progressbar::set_maximum);
                callback(U"value", &progressbar::get_value, &progressbar::set_value);
            }
    };
}