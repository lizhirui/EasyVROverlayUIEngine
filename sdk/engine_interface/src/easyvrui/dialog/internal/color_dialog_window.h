#pragma once

#include "dialog_window.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace easyvrui
{
    class button;
    class combobox;
    class label;
    class numericupdown;
    class render_context;

    class color_dialog_window : public dialog_window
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
            static constexpr rectangle_t NEW_PREVIEW_RECT{564u, 48u, 376u, 72u};
            static constexpr rectangle_t OLD_PREVIEW_RECT{564u, 156u, 376u, 72u};
            static constexpr double PREVIEW_TILE_SIZE = 12.0;
            static constexpr rectangle_t COLOR_FIELD_RECT{20u, 48u, 400u, 400u};
            static constexpr rectangle_t HUE_STRIP_RECT{444u, 48u, 32u, 400u};
            static constexpr rectangle_t ALPHA_STRIP_RECT{508u, 48u, 32u, 400u};
            static constexpr rectangle_t NEW_LABEL_RECT{564u, 12u, 376u, 32u};
            static constexpr rectangle_t OLD_LABEL_RECT{564u, 124u, 376u, 32u};
            static constexpr rectangle_t FIELD_LABEL_RECT{20u, 12u, 400u, 32u};
            static constexpr rectangle_t HUE_LABEL_RECT{428u, 12u, 64u, 32u};
            static constexpr rectangle_t ALPHA_LABEL_RECT{492u, 12u, 64u, 32u};
            static constexpr rectangle_t MODE_RECT{564u, 260u, 376u, 42u};
            static constexpr uint64_t VALUE_LABEL_LEFT = 564u;
            static constexpr uint64_t VALUE_LABEL_WIDTH = 144u;
            static constexpr uint64_t WINDOW_WIDTH = 960u;
            static constexpr uint64_t WINDOW_HEIGHT = 608u;
            static constexpr uint64_t EDITOR_TOP = 316u;
            static constexpr uint64_t EDITOR_STRIDE = 56u;
            static constexpr uint64_t EDITOR_LEFT = VALUE_LABEL_LEFT + VALUE_LABEL_WIDTH;
            static constexpr uint64_t EDITOR_WIDTH = 232u;
            static constexpr uint64_t EDITOR_HEIGHT = 42u;
            static constexpr uint64_t ACTION_WIDTH = 128u;
            static constexpr uint64_t ACTION_HEIGHT = 44u;
            static constexpr uint64_t ACTION_GAP = 16u;
            static constexpr uint64_t ACTION_LEFT = (WINDOW_WIDTH - ((ACTION_WIDTH * 3u) + (ACTION_GAP * 2u))) / 2u;
            static constexpr uint64_t ACTION_TOP = (WINDOW_HEIGHT - 16u) - ACTION_HEIGHT;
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
            explicit color_dialog_window(const std::u32string &name);
            ~color_dialog_window() override;
            uint32_t get_color() const;
            void set_color(uint32_t value);
            uint32_t get_default_color() const;
            void set_default_color(uint32_t value);
            bool get_accepted() const;
            void show() override;
            dialog_result_t show_dialog(window &owner_window) override;
            void render(render_context &context) const override;
    };
}