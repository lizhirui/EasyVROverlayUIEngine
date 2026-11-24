#include "drawing_image.h"
#include "easyvrui/common/require.h"
#include "easyvrui/common/drawing_validation.h"
#include "easyvrui/common/error.h"
#include "driver/image/image_decoder.h"
#include <cstdint>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <utility>
#include <vector>

using namespace std;

drawing_image::drawing_image(uint64_t width, uint64_t height, vector<uint8_t> pixel_data) : WIDTH(width), HEIGHT(height), PIXEL_DATA(move(pixel_data))
{
    easyvrui::validate_drawing_image(width, height, this->PIXEL_DATA.size());
}

uint64_t drawing_image::get_width() const
{
    return WIDTH;
}

shared_ptr<drawing_image> drawing_image::load_file(const filesystem::path &path)
{
    return image_decoder::load_file(path);
}

shared_ptr<drawing_image> drawing_image::load_memory(span<const uint8_t> data)
{
    return image_decoder::load_memory(data);
}

shared_ptr<drawing_image> drawing_image::load_ico(span<const uint8_t> data)
{
    constexpr size_t HEADER_SIZE = 6u;
    REQUIRE((((data.size() >= HEADER_SIZE) && ((data[0u] == 0u) && (data[1u] == 0u))) && ((data[2u] == 1u) && (data[3u] == 0u))) && ((data[4u] != 0u) || (data[5u] != 0u)), easyvrui::error_key_t::invalid_drawing_image);
    return load_memory(data);
}

vector<uint8_t> drawing_image::encode_ico() const
{
    return image_decoder::encode_ico(*this);
}

shared_ptr<const drawing_image> drawing_image::get_administrator_shield()
{
    static const auto SHIELD = image_decoder::load_administrator_shield();
    return SHIELD;
}

uint64_t drawing_image::get_height() const
{
    return HEIGHT;
}

const vector<uint8_t> &drawing_image::get_pixel_data() const
{
    return PIXEL_DATA;
}