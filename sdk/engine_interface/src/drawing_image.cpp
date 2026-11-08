#include "drawing_image.h"
#include "easyvr/common/drawing_validation.h"
#include <cstdint>
#include <utility>
#include <vector>

using namespace std;

drawing_image::drawing_image(uint64_t width, uint64_t height, vector<uint8_t> pixel_data) : WIDTH(width), HEIGHT(height), PIXEL_DATA(move(pixel_data))
{
    easyvr::validate_drawing_image(width, height, this->PIXEL_DATA.size());
}

uint64_t drawing_image::get_width() const
{
    return WIDTH;
}

uint64_t drawing_image::get_height() const
{
    return HEIGHT;
}

const vector<uint8_t> &drawing_image::get_pixel_data() const
{
    return PIXEL_DATA;
}