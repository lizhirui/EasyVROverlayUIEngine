#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "event/event_container.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    class label : public text_control
    {
        private:
            u32string text;
            bool multiline = false;
            horizontal_alignment_t horizontal_alignment = horizontal_alignment_t::left;
            vertical_alignment_t vertical_alignment = vertical_alignment_t::center;

        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_text_changed;
            event_container<event_args_t> on_multiline_changed;
            event_container<event_args_t> on_horizontal_alignment_changed;
            event_container<event_args_t> on_vertical_alignment_changed;

            ENGINE_INTERFACE_API explicit label(const u32string &name);
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);
            ENGINE_INTERFACE_API virtual bool get_multiline() const;
            ENGINE_INTERFACE_API virtual void set_multiline(bool value);
            ENGINE_INTERFACE_API virtual horizontal_alignment_t get_horizontal_alignment() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_alignment(horizontal_alignment_t value);
            ENGINE_INTERFACE_API virtual vertical_alignment_t get_vertical_alignment() const;
            ENGINE_INTERFACE_API virtual void set_vertical_alignment(vertical_alignment_t value);
    };
}