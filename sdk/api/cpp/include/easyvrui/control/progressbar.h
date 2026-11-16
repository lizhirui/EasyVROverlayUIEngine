#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "event/event_container.h"
#include <cstdint>

namespace easyvrui
{
    class progressbar : public control
    {
        private:
            static constexpr int64_t DEFAULT_MAXIMUM = 100;
            int64_t minimum = 0;
            int64_t maximum = DEFAULT_MAXIMUM;
            int64_t value = 0;

        protected:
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
    };
}