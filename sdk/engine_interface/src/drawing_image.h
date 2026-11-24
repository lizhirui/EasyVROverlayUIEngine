#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

class drawing_image
{
    private:
        const uint64_t WIDTH;
        const uint64_t HEIGHT;
        const std::vector<uint8_t> PIXEL_DATA;

    public:
        ENGINE_INTERFACE_API drawing_image(uint64_t width, uint64_t height, std::vector<uint8_t> pixel_data);
        ENGINE_INTERFACE_API static std::shared_ptr<drawing_image> load_file(const std::filesystem::path &path);
        ENGINE_INTERFACE_API static std::shared_ptr<drawing_image> load_memory(std::span<const uint8_t> data);
        ENGINE_INTERFACE_API static std::shared_ptr<drawing_image> load_ico(std::span<const uint8_t> data);
        ENGINE_INTERFACE_API std::vector<uint8_t> encode_ico() const;
        ENGINE_INTERFACE_API static std::shared_ptr<const drawing_image> get_administrator_shield();
        ENGINE_INTERFACE_API uint64_t get_width() const;
        ENGINE_INTERFACE_API uint64_t get_height() const;
        ENGINE_INTERFACE_API const std::vector<uint8_t> &get_pixel_data() const;
};