#pragma once

#include "control_base.h"
#include <memory>
#include <string>

class drawing_image;

namespace easyvr
{
    class control;
    class toolbar;
    class toolbar_button_collection;

    class toolbar_button : public control_base
    {
        private:
            friend class toolbar;
            friend class toolbar_button_collection;
            toolbar *owner = nullptr;
            std::shared_ptr<control> render_node;
            std::shared_ptr<const drawing_image> icon;
            bool separator = false;
            bool enabled = true;
            std::u32string tooltip_text;

            void refresh_owner();

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;

        public:
            event_container<event_data_t &> on_click;
            event_container<event_data_t &> on_icon_changed;

            ENGINE_INTERFACE_API explicit toolbar_button(const std::u32string &name);
            ENGINE_INTERFACE_API control_base *get_parent() const override;
            ENGINE_INTERFACE_API void dispose() override;
            ENGINE_INTERFACE_API virtual const std::shared_ptr<const drawing_image> &get_icon() const;
            ENGINE_INTERFACE_API virtual void set_icon(std::shared_ptr<const drawing_image> value);
            ENGINE_INTERFACE_API virtual bool get_separator() const;
            ENGINE_INTERFACE_API virtual void set_separator(bool value);
            ENGINE_INTERFACE_API virtual bool get_enabled() const;
            ENGINE_INTERFACE_API virtual void set_enabled(bool value);
            ENGINE_INTERFACE_API virtual const std::u32string &get_tooltip_text() const;
            ENGINE_INTERFACE_API virtual void set_tooltip_text(const std::u32string &value);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"separator", &toolbar_button::get_separator, &toolbar_button::set_separator);
                callback(U"enabled", &toolbar_button::get_enabled, &toolbar_button::set_enabled);
                callback(U"tooltip_text", &toolbar_button::get_tooltip_text, &toolbar_button::set_tooltip_text);
            }
    };
}