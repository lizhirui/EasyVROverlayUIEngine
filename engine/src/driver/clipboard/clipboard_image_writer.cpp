#include "clipboard_image_writer.h"
#include "clipboard.h"
#include "common/error.h"
#include "driver/steamvr/vr_screenshot.h"
#include <Windows.h>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <span>
#include <utility>
#include <vector>

using namespace std;

clipboard_image_writer::clipboard_image_writer(function<bool(span<const uint8_t>)> writer) : write_image(move(writer))
{
}

clipboard_image_writer::clipboard_image_writer() : clipboard_image_writer(write_clipboard_image)
{
}

vector<uint8_t> clipboard_image_writer::encode_dib(const screenshot_image_t &image)
{
    constexpr uint64_t PIXEL_BYTE_COUNT = 4u;
    constexpr uint32_t RED_MASK = 0x00ff0000u;
    constexpr uint32_t GREEN_MASK = 0x0000ff00u;
    constexpr uint32_t BLUE_MASK = 0x000000ffu;
    constexpr uint32_t ALPHA_MASK = 0xff000000u;
    constexpr uint16_t PIXEL_BIT_COUNT = 32u;
    REQUIRE((image.width > 0u) && (image.height > 0u), error_key_t::invalid_texture_size);
    REQUIRE((image.width <= static_cast<uint32_t>(numeric_limits<int32_t>::max())) && (image.height <= static_cast<uint32_t>(numeric_limits<int32_t>::max())), error_key_t::texture_address_range);
    uint64_t pixel_count = static_cast<uint64_t>(image.width) * static_cast<uint64_t>(image.height);
    REQUIRE(pixel_count <= (static_cast<uint64_t>(numeric_limits<uint32_t>::max()) / PIXEL_BYTE_COUNT), error_key_t::texture_address_range);
    uint64_t byte_count = pixel_count * PIXEL_BYTE_COUNT;
    REQUIRE(byte_count == static_cast<uint64_t>(image.bgra_data.size()), error_key_t::invalid_texture_pixel_count);
    REQUIRE(byte_count <= static_cast<uint64_t>(numeric_limits<size_t>::max() - sizeof(BITMAPV5HEADER)), error_key_t::texture_address_range);
    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(BITMAPV5HEADER);
    header.bV5Width = static_cast<int32_t>(image.width);
    header.bV5Height = -static_cast<int32_t>(image.height);
    header.bV5Planes = 1u;
    header.bV5BitCount = PIXEL_BIT_COUNT;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5SizeImage = static_cast<uint32_t>(byte_count);
    header.bV5RedMask = RED_MASK;
    header.bV5GreenMask = GREEN_MASK;
    header.bV5BlueMask = BLUE_MASK;
    header.bV5AlphaMask = ALPHA_MASK;
    header.bV5CSType = LCS_sRGB;
    header.bV5Intent = LCS_GM_IMAGES;
    vector<uint8_t> result(sizeof(header) + static_cast<size_t>(byte_count));
    memcpy(result.data(), &header, sizeof(header));
    memcpy(result.data() + sizeof(header), image.bgra_data.data(), image.bgra_data.size());
    return result;
}

void clipboard_image_writer::submit_image(const screenshot_image_t &image, chrono::steady_clock::time_point now)
{
    auto data = encode_dib(image);
    pending_data = move(data);
    attempt_count = 0u;
    next_attempt = now;
    deadline = now + RETRY_TIMEOUT;
}

bool clipboard_image_writer::get_pending() const
{
    return !pending_data.empty();
}

void clipboard_image_writer::cancel_image()
{
    vector<uint8_t>{}.swap(pending_data);
    attempt_count = 0u;
}

bool clipboard_image_writer::update(chrono::steady_clock::time_point now)
{
    if(pending_data.empty() || (now < next_attempt))
    {
        return false;
    }

    if((now >= deadline) || (attempt_count >= MAXIMUM_ATTEMPT_COUNT))
    {
        cancel_image();
        fail(error_key_t::clipboard_image_failed);
    }

    attempt_count++;
    bool written = false;

    try
    {
        written = write_image(pending_data);
    }
    catch(...)
    {
        cancel_image();
        throw;
    }

    if(written)
    {
        cancel_image();
        return true;
    }

    next_attempt = now + RETRY_INTERVAL;
    return false;
}