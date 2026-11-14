#pragma once

#include "dialog_window.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace easyvr
{
    class button;
    class combobox;
    class label;
    class numericupdown;
    class render_context;

    class color_dialog : public dialog_window
    {
        private:
            enum class surface_type_t
            {
                saturation,
                hue,
                alpha,
                new_preview,
                old_preview
            };

            class color_surface;

            struct hsv_t
            {
                double hue = 0.0;
                double saturation = 0.0;
                double brightness = 1.0;
            };

            static constexpr uint32_t CHANNEL_MASK = 0xffu;
            static constexpr uint32_t RED_SHIFT = 24u;
            static constexpr uint32_t GREEN_SHIFT = 16u;
            static constexpr uint32_t BLUE_SHIFT = 8u;
            static constexpr uint32_t OPAQUE_WHITE = 0xffffffffu;
            static constexpr uint32_t PREVIEW_DARK = 0x909090ffu;
            static constexpr uint32_t PREVIEW_LIGHT = 0xe0e0e0ffu;
            static constexpr double HUE_PERIOD = 360.0;
            static constexpr double HUE_SECTOR = 60.0;
            static constexpr double PERCENT_MAXIMUM = 100.0;
            static constexpr rectangle_t NEW_PREVIEW_RECT{584u, 116u, 180u, 72u};
            static constexpr rectangle_t OLD_PREVIEW_RECT{584u, 224u, 180u, 72u};
            static constexpr double PREVIEW_TILE_SIZE = 12.0;
            static constexpr rectangle_t COLOR_FIELD_RECT{40u, 116u, 400u, 400u};
            static constexpr rectangle_t HUE_STRIP_RECT{460u, 116u, 32u, 400u};
            static constexpr rectangle_t ALPHA_STRIP_RECT{514u, 116u, 32u, 400u};
            static constexpr rectangle_t NEW_LABEL_RECT{584u, 80u, 180u, 32u};
            static constexpr rectangle_t OLD_LABEL_RECT{584u, 192u, 180u, 32u};
            static constexpr rectangle_t FIELD_LABEL_RECT{40u, 80u, 400u, 32u};
            static constexpr rectangle_t HUE_LABEL_RECT{452u, 80u, 48u, 32u};
            static constexpr rectangle_t ALPHA_LABEL_RECT{506u, 80u, 48u, 32u};
            static constexpr rectangle_t MODE_RECT{584u, 328u, 220u, 42u};
            static constexpr uint64_t VALUE_LABEL_LEFT = 584u;
            static constexpr uint64_t VALUE_LABEL_WIDTH = 104u;
            static constexpr uint64_t CONFIRM_TOP = 116u;
            static constexpr uint64_t CANCEL_TOP = 176u;
            static constexpr uint64_t DEFAULT_TOP = 236u;
            static constexpr uint64_t WINDOW_WIDTH = 1000u;
            static constexpr uint64_t WINDOW_HEIGHT = 660u;
            static constexpr uint64_t EDITOR_TOP = 384u;
            static constexpr uint64_t EDITOR_STRIDE = 56u;
            static constexpr uint64_t EDITOR_LEFT = 688u;
            static constexpr uint64_t EDITOR_WIDTH = 116u;
            static constexpr uint64_t EDITOR_HEIGHT = 42u;
            static constexpr uint64_t ACTION_LEFT = 832u;
            static constexpr uint64_t ACTION_WIDTH = 128u;
            static constexpr uint64_t ACTION_HEIGHT = 44u;
            std::array<std::shared_ptr<numericupdown>, 4u> rgb_editor_list;
            std::array<std::shared_ptr<label>, 4u> rgb_label_list;
            std::array<std::shared_ptr<numericupdown>, 3u> hsv_editor_list;
            std::array<std::shared_ptr<label>, 3u> hsv_label_list;
            std::shared_ptr<color_surface> saturation_surface;
            std::shared_ptr<color_surface> hue_surface;
            std::shared_ptr<color_surface> alpha_surface;
            std::shared_ptr<color_surface> new_preview_surface;
            std::shared_ptr<color_surface> old_preview_surface;
            std::shared_ptr<combobox> mode_input;
            std::shared_ptr<button> button_default;
            std::shared_ptr<button> button_ok;
            std::shared_ptr<button> button_cancel;
            hsv_t hsv;
            uint32_t color = OPAQUE_WHITE;
            uint32_t original_color = OPAQUE_WHITE;
            uint32_t default_color = OPAQUE_WHITE;
            bool accepted = false;
            bool synchronizing = false;

            static hsv_t convert_to_hsv(uint32_t value, double previous_hue);
            static uint32_t convert_to_rgba(const hsv_t &value, uint32_t alpha);
            static void render_checker(render_context &context, double left, double top, double width, double height);
            void refresh_channel_editor();
            void apply_hsv(const hsv_t &value);
            void rgb_editor_value_changed();
            void hsv_editor_value_changed();
            void mode_input_selection_changed();
            void button_default_click();
            void button_ok_click();
            void button_cancel_click();

        public:
            ENGINE_INTERFACE_API explicit color_dialog(const std::u32string &name);
            ENGINE_INTERFACE_API ~color_dialog() override;
            ENGINE_INTERFACE_API uint32_t get_color() const;
            ENGINE_INTERFACE_API void set_color(uint32_t value);
            ENGINE_INTERFACE_API uint32_t get_default_color() const;
            ENGINE_INTERFACE_API void set_default_color(uint32_t value);
            ENGINE_INTERFACE_API bool get_accepted() const;
            ENGINE_INTERFACE_API std::shared_ptr<dialog_future> show_dialog(window &owner_window);
            ENGINE_INTERFACE_API void render(render_context &context) const override;
    };
}