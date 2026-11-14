#pragma once

#include "easyvr/control/window.h"
#include "easyvr/render/render_context.h"
#include <string>

class designer_preview_window : public easyvr::window
{
    protected:
        void render(easyvr::render_context &context) const override;

    public:
        explicit designer_preview_window(const std::u32string &name);
        void set_visible(bool value) override;
};