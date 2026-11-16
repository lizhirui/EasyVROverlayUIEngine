#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "event/event_container.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    class label : public text_control
    {
        private:
            u32string text;

        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_text_changed;

            ENGINE_INTERFACE_API explicit label(const u32string &name);
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
    };
}