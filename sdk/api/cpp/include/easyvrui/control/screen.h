#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "event/event_container.h"
#include <cstdint>
#include <string>

namespace easyvrui
{
    class screen : public control
    {
        private:
            friend class ui_runtime;
            uint64_t screen_id = 0u;
            bool screen_available = false;

            void update_capture_state(bool available);

        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_screen_id_changed;
            event_container<event_data_t &> on_screen_unavailable;
            event_container<event_data_t &> on_screen_restored;

            ENGINE_INTERFACE_API explicit screen(const std::u32string &name);
            ENGINE_INTERFACE_API virtual uint64_t get_screen_id() const;
            ENGINE_INTERFACE_API virtual void set_screen_id(uint64_t value);
            ENGINE_INTERFACE_API virtual bool get_screen_available() const;
    };
}