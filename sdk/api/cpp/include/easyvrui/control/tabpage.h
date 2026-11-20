#pragma once

#include "engine_interface_api.h"
#include "panel.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    class tabpage : public panel
    {
        private:
            u32string text;

        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_text_changed;

            ENGINE_INTERFACE_API explicit tabpage(const u32string &name);
            ENGINE_INTERFACE_API ~tabpage() override;
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
    };
}