#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "common/value.h"
#include "render/render_style.h"
#include "event/event_container.h"
#include <cstdint>
#include <string>

namespace easyvrui
{
    using std::u32string;

    class text_control : public control
    {
        protected:
            uint32_t foreground_color = render_style::TEXT_FOREGROUND_COLOR;
            font_t font;

            ENGINE_INTERFACE_API text_control(const u32string &name, const u32string &type);

        public:
            event_container<event_data_t &> on_foreground_color_changed;
            event_container<event_data_t &> on_font_changed;

            ENGINE_INTERFACE_API virtual uint32_t get_foreground_color() const;
            ENGINE_INTERFACE_API virtual void set_foreground_color(uint32_t value);
            ENGINE_INTERFACE_API virtual const font_t &get_font() const;
            ENGINE_INTERFACE_API virtual void set_font(const font_t &value);
    };
}