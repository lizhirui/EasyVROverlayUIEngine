#include "clipboard_image_writer.h"
#include "clipboard.h"
#include "common/error.h"
#include "driver/steamvr/vr_screenshot.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <utility>
#include <vector>

using namespace std;

clipboard_image_writer::clipboard_image_writer(function<bool(const clipboard_image_data_t &)> writer) : write_image(move(writer))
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

vector<uint8_t> clipboard_image_writer::encode_legacy_dib(const screenshot_image_t &image)
{
    static constexpr size_t SOURCE_PIXEL_SIZE = 4u;
    static constexpr size_t DESTINATION_PIXEL_SIZE = 3u;
    static constexpr size_t ROW_ALIGNMENT_MASK = 3u;
    size_t source_stride = static_cast<size_t>(image.width) * SOURCE_PIXEL_SIZE;
    size_t stride = ((static_cast<size_t>(image.width) * DESTINATION_PIXEL_SIZE) + ROW_ALIGNMENT_MASK) & ~ROW_ALIGNMENT_MASK;
    BITMAPINFOHEADER header{};
    header.biSize = sizeof(header);
    header.biWidth = static_cast<int32_t>(image.width);
    header.biHeight = static_cast<int32_t>(image.height);
    header.biPlanes = 1u;
    header.biBitCount = 24u;
    header.biCompression = BI_RGB;
    header.biSizeImage = static_cast<uint32_t>(stride * static_cast<size_t>(image.height));
    vector<uint8_t> result(sizeof(header) + static_cast<size_t>(header.biSizeImage));
    memcpy(result.data(), &header, sizeof(header));

    for(size_t row = 0u;row < static_cast<size_t>(image.height);row++)
    {
        auto source = image.bgra_data.data() + (((static_cast<size_t>(image.height) - row) - size_t{1u}) * source_stride);
        auto destination = result.data() + (sizeof(header) + (row * stride));

        for(size_t column = 0u;column < static_cast<size_t>(image.width);column++)
        {
            memcpy(destination + (column * DESTINATION_PIXEL_SIZE), source + (column * SOURCE_PIXEL_SIZE), DESTINATION_PIXEL_SIZE);
        }
    }

    return result;
}

vector<uint8_t> clipboard_image_writer::encode_png(const screenshot_image_t &image, span<uint8_t> pixel)
{
    HRESULT status = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    if(FAILED(status) && (status != RPC_E_CHANGED_MODE))
    {
        return {};
    }

    auto uninitialize = [](HRESULT *)
    {
        CoUninitialize();
    };

    unique_ptr<HRESULT, decltype(uninitialize)> apartment(SUCCEEDED(status) ? &status : nullptr, uninitialize);
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    Microsoft::WRL::ComPtr<IStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapEncoder> encoder;
    Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    constexpr uint32_t PIXEL_BYTE_COUNT = 4u;

    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
    FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.GetAddressOf())) ||
    FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.GetAddressOf())) ||
    FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
    FAILED(encoder->CreateNewFrame(frame.GetAddressOf(), nullptr)) ||
    FAILED(frame->Initialize(nullptr)) ||
    FAILED(frame->SetSize(image.width, image.height)) ||
    FAILED(frame->SetPixelFormat(&format)) || !IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA) ||
    FAILED(frame->WritePixels(image.height, image.width * PIXEL_BYTE_COUNT, static_cast<uint32_t>(pixel.size()), pixel.data())) ||

    FAILED(frame->Commit()) || FAILED(encoder->Commit()))
    {
        return {};
    }

    STATSTG stream_stat{};

    if(FAILED(stream->Stat(&stream_stat, STATFLAG_NONAME)) || (stream_stat.cbSize.QuadPart > static_cast<uint64_t>(numeric_limits<uint32_t>::max())) || FAILED(stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr)))
    {
        return {};
    }

    vector<uint8_t> png(static_cast<size_t>(stream_stat.cbSize.QuadPart));
    ULONG read_count = 0u;

    if(FAILED(stream->Read(png.data(), static_cast<uint32_t>(png.size()), &read_count)) || (static_cast<size_t>(read_count) != png.size()))
    {
        return {};
    }

    return png;
}

void clipboard_image_writer::submit_image(const screenshot_image_t &image, chrono::steady_clock::time_point now)
{
    auto dib_v5 = encode_dib(image);
    auto dib = encode_legacy_dib(image);
    auto png = encode_png(image, span<uint8_t>(dib_v5).subspan(sizeof(BITMAPV5HEADER)));
    pending_data = {move(dib_v5), move(dib), move(png)};
    attempt_count = 0u;
    next_attempt = now;
    deadline = now + RETRY_TIMEOUT;
}

bool clipboard_image_writer::get_pending() const
{
    return !pending_data.dib_v5.empty();
}

void clipboard_image_writer::cancel_image()
{
    pending_data = {};
    attempt_count = 0u;
}

bool clipboard_image_writer::update(chrono::steady_clock::time_point now)
{
    if(!get_pending() || (now < next_attempt))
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