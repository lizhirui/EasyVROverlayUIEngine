#pragma once

#include "button.h"
#include <cstdint>
#include <memory>
#include <string>

class drawing_image;

namespace easyvrui
{
    class toolbar;

    class toolbar_button : public button
    {
        private:
            friend class toolbar;
            class implementation;
            std::unique_ptr<implementation> state;

            uint64_t get_layout_width(uint64_t extent) const;
            void render_separator(render_context &context) const;

        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_data_t &> on_icon_changed;

            ENGINE_INTERFACE_API explicit toolbar_button(const std::u32string &name);
            ENGINE_INTERFACE_API ~toolbar_button() override;
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const std::shared_ptr<const drawing_image> &get_icon() const;
            ENGINE_INTERFACE_API virtual void set_icon(std::shared_ptr<const drawing_image> value);
            ENGINE_INTERFACE_API virtual bool get_separator() const;
            ENGINE_INTERFACE_API virtual void set_separator(bool value);
            ENGINE_INTERFACE_API virtual const std::u32string &get_tooltip_text() const;
            ENGINE_INTERFACE_API virtual void set_tooltip_text(const std::u32string &value);
    };
}