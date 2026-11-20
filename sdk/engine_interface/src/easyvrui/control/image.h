#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "event/event_container.h"
#include <memory>
#include <string>
#include <string_view>

class drawing_image;

namespace easyvrui
{
    enum class image_stretch_mode_t
    {
        fill,
        contain,
        cover,
        none
    };

    class image : public control
    {
        private:
            std::shared_ptr<const drawing_image> source;
            image_stretch_mode_t stretch_mode = image_stretch_mode_t::contain;

        protected:
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_source_changed;
            event_container<event_args_t> on_stretch_mode_changed;
            event_container<event_args_t> on_source_unavailable;

            ENGINE_INTERFACE_API explicit image(const std::u32string &name);
            ENGINE_INTERFACE_API virtual const std::shared_ptr<const drawing_image> &get_source() const;
            ENGINE_INTERFACE_API virtual void set_source(std::shared_ptr<const drawing_image> value);
            ENGINE_INTERFACE_API virtual image_stretch_mode_t get_stretch_mode() const;
            ENGINE_INTERFACE_API virtual void set_stretch_mode(image_stretch_mode_t value);
    };
}