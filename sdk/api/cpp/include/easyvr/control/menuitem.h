#pragma once

#include "menu_container.h"
#include <memory>

class drawing_image;

namespace easyvr
{
    class menuitem : public menu_container
    {
        private:
            std::u32string text;
            std::u32string shortcut;
            std::shared_ptr<const drawing_image> icon;
            bool checkable = false;
            bool checked = false;
            bool separator = false;

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;

        public:
            event_container<event_data_t &> on_text_changed;
            event_container<event_data_t &> on_icon_changed;
            event_container<event_data_t &> on_shortcut_changed;
            event_container<event_data_t &> on_checkable_changed;
            event_container<event_data_t &> on_checked_changed;
            event_container<event_data_t &> on_separator_changed;
            event_container<event_data_t &> on_opening;
            event_container<event_data_t &> on_closed;

            ENGINE_INTERFACE_API explicit menuitem(const std::u32string &name);
            ENGINE_INTERFACE_API virtual const std::u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const std::u32string &value);
            ENGINE_INTERFACE_API virtual const std::shared_ptr<const drawing_image> &get_icon() const;
            ENGINE_INTERFACE_API virtual void set_icon(std::shared_ptr<const drawing_image> value);
            ENGINE_INTERFACE_API virtual const std::u32string &get_shortcut() const;
            ENGINE_INTERFACE_API virtual void set_shortcut(const std::u32string &value);
            ENGINE_INTERFACE_API virtual bool get_checkable() const;
            ENGINE_INTERFACE_API virtual void set_checkable(bool value);
            ENGINE_INTERFACE_API virtual bool get_checked() const;
            ENGINE_INTERFACE_API virtual void set_checked(bool value);
            ENGINE_INTERFACE_API virtual bool get_separator() const;
            ENGINE_INTERFACE_API virtual void set_separator(bool value);
            ENGINE_INTERFACE_API virtual menuitem_collection &get_submenu();
            ENGINE_INTERFACE_API virtual const menuitem_collection &get_submenu() const;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"text", &menuitem::get_text, &menuitem::set_text);
                callback(U"shortcut", &menuitem::get_shortcut, &menuitem::set_shortcut);
                callback(U"checkable", &menuitem::get_checkable, &menuitem::set_checkable);
                callback(U"checked", &menuitem::get_checked, &menuitem::set_checked);
                callback(U"separator", &menuitem::get_separator, &menuitem::set_separator);
            }
    };
}