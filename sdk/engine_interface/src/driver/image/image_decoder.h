#pragma once

#include <filesystem>
#include <memory>
#include <cstdint>
#include <span>
#include <vector>

class drawing_image;

class image_decoder
{
    private:
        class implementation;

    public:
        static std::shared_ptr<drawing_image> load_file(const std::filesystem::path &path);
        static std::shared_ptr<drawing_image> load_memory(std::span<const uint8_t> data);
        static std::vector<uint8_t> encode_ico(const drawing_image &image);
        static std::shared_ptr<drawing_image> load_administrator_shield();
        static std::shared_ptr<drawing_image> render_file_icon(const drawing_image &image, uint32_t size, bool administrator_badge);
};