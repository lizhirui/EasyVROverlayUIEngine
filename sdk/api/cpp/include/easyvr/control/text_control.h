#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "common/value.h"
#include "render/render_style.h"
#include "event/event_container.h"
#include <cstdint>
#include <string>

namespace easyvr
{
    using std::u32string;

    class text_control : public control
    {
        protected:
            uint32_t foreground_color = render_style::TEXT_FOREGROUND_COLOR;
            font_t font;

            ENGINE_INTERFACE_API text_control(const u32string &name, const u32string &type);
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;

        public:
            event_container<event_data_t &> on_foreground_color_changed;
            event_container<event_data_t &> on_font_changed;

            ENGINE_INTERFACE_API uint32_t get_foreground_color() const;
            ENGINE_INTERFACE_API void set_foreground_color(uint32_t value);
            ENGINE_INTERFACE_API const font_t &get_font() const;
            ENGINE_INTERFACE_API void set_font(const font_t &value);
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"foreground_color", &text_control::get_foreground_color, &text_control::set_foreground_color);
                callback(U"font", &text_control::get_font, &text_control::set_font);
            }
    };
}