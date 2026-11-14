#pragma once

#include "drawing_image.h"
#include "easyvr/control/control.h"
#include <array>
#include <cstdint>
#include <string>

class drawing_control : public easyvr::control
{
    private:
        static constexpr uint32_t BACKGROUND_COLOR = 0x182b42ffu;
        static constexpr uint32_t BORDER_COLOR = 0x6387a8ffu;
        static constexpr uint32_t ELLIPSE_FILL_COLOR = 0x42a5f5ffu;
        static constexpr uint32_t ELLIPSE_OUTLINE_COLOR = 0xb6e0ffffu;
        static constexpr uint32_t CIRCLE_FILL_COLOR = 0x76d7a6ffu;
        static constexpr uint32_t CIRCLE_OUTLINE_COLOR = 0xe5fff1ffu;
        static constexpr uint32_t PATH_FILL_COLOR = 0xf4b95fffu;
        static constexpr uint32_t PATH_OUTLINE_COLOR = 0xffe4b5ffu;
        static constexpr double INSET = 2.0;
        static constexpr double CORNER_RADIUS = 12.0;
        static constexpr std::array<double, 2u> ELLIPSE_CENTER{42.0, 36.0};
        static constexpr std::array<double, 2u> ELLIPSE_RADIUS_PAIR{28.0, 18.0};
        static constexpr std::array<double, 2u> CIRCLE_CENTER{108.0, 36.0};
        static constexpr double CIRCLE_RADIUS = 18.0;
        static constexpr std::array<double, 2u> IMAGE_ORIGIN{150.0, 12.0};
        static constexpr double IMAGE_EXTENT = 48.0;
        static constexpr double IMAGE_OPACITY = 0.85;
        static constexpr uint64_t IMAGE_WIDTH = 2u;
        static constexpr uint64_t IMAGE_HEIGHT = 2u;
        static constexpr std::array<uint8_t, 16u> IMAGE_PIXEL_DATA{255u, 96u, 64u, 255u, 64u, 220u, 144u, 255u, 80u, 128u, 255u, 255u, 255u, 220u, 96u, 128u};
        static constexpr std::array<double, 2u> PATH_START{238.0, 55.0};
        static constexpr std::array<double, 2u> PATH_LINE_END{218.0, 24.0};
        static constexpr std::array<double, 2u> PATH_QUADRATIC_CONTROL{246.0, 4.0};
        static constexpr std::array<double, 2u> PATH_QUADRATIC_END{275.0, 24.0};
        static constexpr std::array<double, 2u> PATH_CUBIC_FIRST_CONTROL{290.0, 8.0};
        static constexpr std::array<double, 2u> PATH_CUBIC_SECOND_CONTROL{316.0, 32.0};
        static constexpr std::array<double, 2u> PATH_CUBIC_END{292.0, 55.0};
        static constexpr std::array<double, 2u> PATH_ARC_RADIUS_PAIR{30.0, 18.0};
        static constexpr double PATH_ARC_ROTATION = 5.0;
        drawing_image image;

    protected:
        void render(easyvr::render_context &context) const override;

    public:
        explicit drawing_control(const std::u32string &name);
};