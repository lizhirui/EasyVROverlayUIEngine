#pragma once

#include "menu_container.h"
#include <memory>
#include <string>

class drawing_image;

namespace easyvrui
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
    };
}