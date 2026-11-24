#pragma once

#include "text_control.h"
#include <vector>

namespace easyvrui
{
    class rich_label : public text_control
    {
        private:
            std::vector<rich_text_t> rich_text_list;
            bool multiline = false;
            horizontal_alignment_t horizontal_alignment = horizontal_alignment_t::left;
            vertical_alignment_t vertical_alignment = vertical_alignment_t::center;

        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_rich_text_list_changed;
            event_container<event_args_t> on_multiline_changed;
            event_container<event_args_t> on_horizontal_alignment_changed;
            event_container<event_args_t> on_vertical_alignment_changed;

            ENGINE_INTERFACE_API explicit rich_label(const std::u32string &name);
            ENGINE_INTERFACE_API virtual const std::vector<rich_text_t> &get_rich_text_list() const;
            ENGINE_INTERFACE_API virtual void set_rich_text_list(const std::vector<rich_text_t> &value);
            ENGINE_INTERFACE_API virtual bool get_multiline() const;
            ENGINE_INTERFACE_API virtual void set_multiline(bool value);
            ENGINE_INTERFACE_API virtual horizontal_alignment_t get_horizontal_alignment() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_alignment(horizontal_alignment_t value);
            ENGINE_INTERFACE_API virtual vertical_alignment_t get_vertical_alignment() const;
            ENGINE_INTERFACE_API virtual void set_vertical_alignment(vertical_alignment_t value);
    };
}