#pragma once

#include "engine_interface_api.h"
#include "panel.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    class tabpage : public panel
    {
        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            ENGINE_INTERFACE_API explicit tabpage(const u32string &name);
            ENGINE_INTERFACE_API ~tabpage() override;
    };
}