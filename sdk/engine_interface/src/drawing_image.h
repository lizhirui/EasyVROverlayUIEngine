#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <vector>

class drawing_image
{
    private:
        const uint64_t WIDTH;
        const uint64_t HEIGHT;
        const std::vector<uint8_t> PIXEL_DATA;

    public:
        ENGINE_INTERFACE_API drawing_image(uint64_t width, uint64_t height, std::vector<uint8_t> pixel_data);
        ENGINE_INTERFACE_API uint64_t get_width() const;
        ENGINE_INTERFACE_API uint64_t get_height() const;
        ENGINE_INTERFACE_API const std::vector<uint8_t> &get_pixel_data() const;
};