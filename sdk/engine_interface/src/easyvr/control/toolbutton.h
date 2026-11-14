#pragma once

#include "button.h"
#include <memory>

class drawing_image;

namespace easyvr
{
    class toolbutton : public button
    {
        private:
            static constexpr double ICON_PADDING = 6.0;
            static constexpr double DISABLED_OPACITY = 0.4;
            std::shared_ptr<const drawing_image> icon_source;
            u32string tooltip_text;

        protected:
            void get_property_container(property_container &result) const override;
            void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            void render(render_context &context) const override;
            void render_overlay(render_context &context) const override;

        public:
            event_container<event_data_t &> on_icon_source_changed;

            explicit toolbutton(const u32string &name);
            virtual const std::shared_ptr<const drawing_image> &get_icon_source() const;
            virtual void set_icon_source(std::shared_ptr<const drawing_image> value);
            virtual const u32string &get_tooltip_text() const;
            virtual void set_tooltip_text(const u32string &value);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"tooltip_text", &toolbutton::get_tooltip_text, &toolbutton::set_tooltip_text);
            }
    };
}