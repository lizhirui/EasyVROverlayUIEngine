#pragma once

#include "text_control.h"
#include <vector>

namespace easyvr
{
    class toolbutton;

    class tooltip : public text_control
    {
        private:
            static constexpr double TEXT_PADDING = 8.0;
            static constexpr double TARGET_GAP = 6.0;
            static constexpr double LINE_HEIGHT_SCALE = 1.35;
            static constexpr uint32_t BACKGROUND_COLOR = 0x182534ffu;
            uint64_t target_id = 0u;
            u32string text;
            friend class toolbutton;

            static std::vector<u32string> get_line_list(render_context &context, const u32string &value, const font_t &face, double width, size_t maximum_line_count);
            static void render_tip(render_context &context, const control &target, const u32string &value, const font_t &face, uint32_t foreground, uint32_t background);

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            ENGINE_INTERFACE_API explicit tooltip(const u32string &name);
            ENGINE_INTERFACE_API virtual control *get_target() const;
            ENGINE_INTERFACE_API virtual void set_target(control *value);
            ENGINE_INTERFACE_API virtual const u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const u32string &value);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"text", &tooltip::get_text, &tooltip::set_text);
            }
    };
}