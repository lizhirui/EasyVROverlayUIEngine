#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "event/event_container.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    class button : public text_control
    {
        private:
            u32string text;

        protected:
            ENGINE_INTERFACE_API button(const u32string &name, const u32string &type);
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_text_changed;

            ENGINE_INTERFACE_API explicit button(const u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
    };
}