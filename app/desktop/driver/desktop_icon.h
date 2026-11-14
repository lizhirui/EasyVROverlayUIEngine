#pragma once

#include <filesystem>
#include <cstdint>
#include <memory>
#include <span>

class drawing_image;

class desktop_icon
{
    public:
        static std::shared_ptr<const drawing_image> load(const std::filesystem::path &path, std::span<const uint8_t> data = {});
};