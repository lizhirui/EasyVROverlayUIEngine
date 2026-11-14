#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "event/event_container.h"
#include <memory>
#include <string>
#include <string_view>

class drawing_image;

namespace easyvr
{
    class image : public control
    {
        private:
            static constexpr std::u32string_view MODE_FILL = U"fill";
            static constexpr std::u32string_view MODE_CONTAIN = U"contain";
            static constexpr std::u32string_view MODE_COVER = U"cover";
            static constexpr std::u32string_view MODE_NONE = U"none";
            std::shared_ptr<const drawing_image> source;
            std::u32string stretch_mode = std::u32string(MODE_CONTAIN);

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_source_changed;
            event_container<event_data_t &> on_stretch_mode_changed;
            event_container<event_data_t &> on_source_unavailable;

            ENGINE_INTERFACE_API explicit image(const std::u32string &name);
            ENGINE_INTERFACE_API virtual const std::shared_ptr<const drawing_image> &get_source() const;
            ENGINE_INTERFACE_API virtual void set_source(std::shared_ptr<const drawing_image> value);
            ENGINE_INTERFACE_API virtual const std::u32string &get_stretch_mode() const;
            ENGINE_INTERFACE_API virtual void set_stretch_mode(const std::u32string &value);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"stretch_mode", &image::get_stretch_mode, &image::set_stretch_mode);
            }
    };
}