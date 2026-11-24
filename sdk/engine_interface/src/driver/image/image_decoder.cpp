#include "image_decoder.h"
#include "easyvrui/common/require.h"
#include "drawing_image.h"
#include "easyvrui/common/error.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace std;

class image_decoder::implementation
{
    private:
        static constexpr uint32_t PIXEL_BYTES = 4u;
        static constexpr uint32_t MAXIMUM_ICON_DIMENSION = 256u;
        static constexpr uint32_t ICON_IMAGE_OFFSET = 22u;
        static constexpr uint32_t BYTE_BIT_COUNT = 8u;
        bool initialized = false;
        Microsoft::WRL::ComPtr<IWICImagingFactory> factory;

        void require_success(HRESULT result) const
        {
            REQUIRE(SUCCEEDED(result), easyvrui::error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(result)));
        }

        static void append_little_endian(vector<uint8_t> &data, uint32_t value, size_t count)
        {
            for(size_t index = 0u;index < count;index++)
            {
                data.push_back(static_cast<uint8_t>(value & static_cast<uint32_t>(numeric_limits<uint8_t>::max())));
                value >>= BYTE_BIT_COUNT;
            }
        }

        shared_ptr<drawing_image> decode_image(IWICBitmapDecoder &decoder) const
        {
            uint32_t frame_count = 0u;
            require_success(decoder.GetFrameCount(&frame_count));
            REQUIRE(frame_count > 0u, easyvrui::error_key_t::invalid_drawing_image);
            Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
            uint64_t selected_area = 0u;

            for(uint32_t index = 0u;index < frame_count;index++)
            {
                Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> candidate;
                require_success(decoder.GetFrame(index, (&candidate)));
                uint32_t width = 0u;
                uint32_t height = 0u;
                require_success(candidate->GetSize(&width, &height));
                uint64_t area = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);

                if(area > selected_area)
                {
                    frame = candidate;
                    selected_area = area;
                }
            }

            REQUIRE(frame != nullptr, easyvrui::error_key_t::invalid_drawing_image);
            return decode_bitmap(*frame.Get());
        }

        shared_ptr<drawing_image> decode_bitmap(IWICBitmapSource &bitmap) const
        {
            Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
            require_success(factory->CreateFormatConverter(&converter));
            require_success(converter->Initialize(&bitmap, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom));
            uint32_t width = 0u;
            uint32_t height = 0u;
            require_success(converter->GetSize(&width, &height));
            REQUIRE((width > 0u) && (height > 0u), easyvrui::error_key_t::invalid_drawing_image);
            REQUIRE(width <= (numeric_limits<uint32_t>::max() / PIXEL_BYTES), easyvrui::error_key_t::drawing_image_size_overflow);
            uint32_t stride = width * PIXEL_BYTES;
            REQUIRE((width <= static_cast<uint32_t>(numeric_limits<int32_t>::max())) && (height <= static_cast<uint32_t>(numeric_limits<int32_t>::max())), easyvrui::error_key_t::drawing_image_size_overflow);
            REQUIRE(static_cast<uint64_t>(stride) <= (static_cast<uint64_t>(numeric_limits<size_t>::max()) / static_cast<uint64_t>(height)), easyvrui::error_key_t::drawing_image_size_overflow);
            vector<uint8_t> pixel_data(static_cast<size_t>(stride) * static_cast<size_t>(height));

            for(uint32_t row = 0u;row < height;row++)
            {
                WICRect rectangle{0, static_cast<int32_t>(row), static_cast<int32_t>(width), 1};
                require_success(converter->CopyPixels(&rectangle, stride, stride, pixel_data.data() + (static_cast<size_t>(row) * static_cast<size_t>(stride))));
            }

            return make_shared<drawing_image>(static_cast<uint64_t>(width), static_cast<uint64_t>(height), move(pixel_data));
        }

        shared_ptr<drawing_image> resize_icon(const drawing_image &source, uint32_t width, uint32_t height) const
        {
            const auto &pixel_data = source.get_pixel_data();
            REQUIRE((source.get_width() <= (numeric_limits<uint32_t>::max() / PIXEL_BYTES)) && (pixel_data.size() <= static_cast<size_t>(numeric_limits<uint32_t>::max())), easyvrui::error_key_t::drawing_image_size_overflow);
            Microsoft::WRL::ComPtr<IWICBitmap> bitmap;
            uint32_t source_width = static_cast<uint32_t>(source.get_width());
            require_success(factory->CreateBitmapFromMemory(source_width, static_cast<uint32_t>(source.get_height()), GUID_WICPixelFormat32bppRGBA, source_width * PIXEL_BYTES, static_cast<uint32_t>(pixel_data.size()), const_cast<uint8_t *>(pixel_data.data()), bitmap.GetAddressOf()));
            Microsoft::WRL::ComPtr<IWICBitmapScaler> scaler;
            require_success(factory->CreateBitmapScaler(scaler.GetAddressOf()));
            require_success(scaler->Initialize(bitmap.Get(), width, height, WICBitmapInterpolationModeFant));
            return decode_bitmap(*scaler.Get());
        }

        static void blend_icon(vector<uint8_t> &target, uint32_t size, const drawing_image &source, uint32_t left, uint32_t top)
        {
            const auto &pixel = source.get_pixel_data();
            size_t width = static_cast<size_t>(source.get_width());
            size_t height = static_cast<size_t>(source.get_height());

            for(size_t row = 0u;row < height;row++)
            {
                for(size_t column = 0u;column < width;column++)
                {
                    size_t source_index = ((row * width) + column) * PIXEL_BYTES;
                    size_t target_index = ((((row + top) * size) + column) + left) * PIXEL_BYTES;
                    uint32_t alpha = pixel[source_index + 3u];
                    uint32_t background = static_cast<uint32_t>(target[target_index + 3u]) * (255u - alpha);
                    uint32_t combined = (alpha * 255u) + background;

                    if(combined == 0u)
                    {
                        continue;
                    }

                    for(size_t channel = 0u;channel < 3u;channel++)
                    {
                        uint32_t foreground = (static_cast<uint32_t>(pixel[source_index + channel]) * alpha) * 255u;
                        uint32_t retained = static_cast<uint32_t>(target[target_index + channel]) * background;
                        target[target_index + channel] = static_cast<uint8_t>(((foreground + retained) + (combined / 2u)) / combined);
                    }

                    target[target_index + 3u] = static_cast<uint8_t>((combined + 127u) / 255u);
                }
            }
        }

    public:
        implementation()
        {
            HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            REQUIRE(SUCCEEDED(result) || (result == RPC_E_CHANGED_MODE), easyvrui::error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(result)));
            initialized = SUCCEEDED(result);
        }

        ~implementation()
        {
            factory.Reset();

            if(initialized)
            {
                CoUninitialize();
            }
        }

        void initialize_factory()
        {
            require_success(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
        }

        shared_ptr<drawing_image> decode_administrator_shield() const
        {
            HICON icon = LoadIconW(nullptr, IDI_SHIELD);

            if(!icon)
            {
                return {};
            }

            Microsoft::WRL::ComPtr<IWICBitmap> bitmap;
            require_success(factory->CreateBitmapFromHICON(icon, bitmap.GetAddressOf()));
            return decode_bitmap(*bitmap.Get());
        }

        shared_ptr<drawing_image> render_icon(const drawing_image &image, uint32_t size, bool administrator_badge) const
        {
            REQUIRE((size > 0u) && (size <= MAXIMUM_ICON_DIMENSION), easyvrui::error_key_t::invalid_drawing_image);
            vector<uint8_t> pixel_data((static_cast<size_t>(size) * static_cast<size_t>(size)) * PIXEL_BYTES);
            double scale = static_cast<double>(size) / static_cast<double>(max(image.get_width(), image.get_height()));
            uint32_t width = max(1u, static_cast<uint32_t>(round(static_cast<double>(image.get_width()) * scale)));
            uint32_t height = max(1u, static_cast<uint32_t>(round(static_cast<double>(image.get_height()) * scale)));

            if((image.get_width() == width) && (image.get_height() == height))
            {
                blend_icon(pixel_data, size, image, (size - width) / 2u, (size - height) / 2u);
            }
            else
            {
                auto resized = resize_icon(image, width, height);
                blend_icon(pixel_data, size, *resized, (size - width) / 2u, (size - height) / 2u);
            }

            if(administrator_badge)
            {
                auto shield = drawing_image::get_administrator_shield();

                if(shield)
                {
                    uint32_t edge = max(1u, size / 2u);
                    auto resized = resize_icon(*shield, edge, edge);
                    blend_icon(pixel_data, size, *resized, size - edge, size - edge);
                }
            }

            return make_shared<drawing_image>(size, size, move(pixel_data));
        }

        shared_ptr<drawing_image> decode_file(const filesystem::path &path) const
        {
            Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
            require_success(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, (&decoder)));
            return decode_image(*decoder.Get());
        }

        shared_ptr<drawing_image> decode_memory(span<const uint8_t> data) const
        {
            REQUIRE(!data.empty(), easyvrui::error_key_t::invalid_drawing_image);
            REQUIRE(data.size() <= static_cast<size_t>(numeric_limits<uint32_t>::max()), easyvrui::error_key_t::drawing_image_size_overflow);
            vector<uint8_t> owned(data.begin(), data.end());
            Microsoft::WRL::ComPtr<IWICStream> stream;
            require_success(factory->CreateStream(&stream));
            require_success(stream->InitializeFromMemory(owned.data(), static_cast<uint32_t>(owned.size())));
            Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
            require_success(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, (&decoder)));
            return decode_image(*decoder.Get());
        }

        vector<uint8_t> encode_image(const drawing_image &image) const
        {
            REQUIRE((image.get_width() <= static_cast<uint64_t>(MAXIMUM_ICON_DIMENSION)) && (image.get_height() <= static_cast<uint64_t>(MAXIMUM_ICON_DIMENSION)), easyvrui::error_key_t::invalid_drawing_image);
            uint32_t width = static_cast<uint32_t>(image.get_width());
            uint32_t height = static_cast<uint32_t>(image.get_height());
            Microsoft::WRL::ComPtr<IStream> stream;
            require_success(CreateStreamOnHGlobal(nullptr, TRUE, (&stream)));
            Microsoft::WRL::ComPtr<IWICBitmapEncoder> encoder;
            require_success(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, (&encoder)));
            require_success(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
            Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
            require_success(encoder->CreateNewFrame((&frame), nullptr));
            require_success(frame->Initialize(nullptr));
            require_success(frame->SetSize(width, height));
            WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
            require_success(frame->SetPixelFormat(&format));
            REQUIRE(IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA), easyvrui::error_key_t::invalid_drawing_image);
            auto pixel = image.get_pixel_data();

            for(size_t offset = 0u;offset < pixel.size();offset += static_cast<size_t>(PIXEL_BYTES))
            {
                swap(pixel[offset], pixel[offset + size_t{2u}]);
            }

            require_success(frame->WritePixels(height, width * PIXEL_BYTES, static_cast<uint32_t>(pixel.size()), pixel.data()));
            require_success(frame->Commit());
            require_success(encoder->Commit());
            STATSTG stat{};
            require_success(stream->Stat(&stat, STATFLAG_NONAME));
            REQUIRE(stat.cbSize.QuadPart <= static_cast<uint64_t>(numeric_limits<uint32_t>::max()), easyvrui::error_key_t::drawing_image_size_overflow);
            vector<uint8_t> png(static_cast<size_t>(stat.cbSize.QuadPart));
            require_success(stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr));
            ULONG read_count = 0u;
            require_success(stream->Read(png.data(), static_cast<uint32_t>(png.size()), &read_count));
            REQUIRE(static_cast<size_t>(read_count) == png.size(), easyvrui::error_key_t::invalid_drawing_image);
            vector<uint8_t> result;
            append_little_endian(result, 0u, sizeof(uint16_t));
            append_little_endian(result, 1u, sizeof(uint16_t));
            append_little_endian(result, 1u, sizeof(uint16_t));
            result.push_back((width == MAXIMUM_ICON_DIMENSION) ? uint8_t{0u} : static_cast<uint8_t>(width));
            result.push_back((height == MAXIMUM_ICON_DIMENSION) ? uint8_t{0u} : static_cast<uint8_t>(height));
            append_little_endian(result, 0u, sizeof(uint16_t));
            append_little_endian(result, 1u, sizeof(uint16_t));
            append_little_endian(result, PIXEL_BYTES * BYTE_BIT_COUNT, sizeof(uint16_t));
            append_little_endian(result, static_cast<uint32_t>(png.size()), sizeof(uint32_t));
            append_little_endian(result, ICON_IMAGE_OFFSET, sizeof(uint32_t));
            result.insert(result.end(), png.begin(), png.end());
            return result;
        }
};

shared_ptr<drawing_image> image_decoder::load_file(const filesystem::path &path)
{
    implementation decoder;
    decoder.initialize_factory();
    return decoder.decode_file(path);
}

shared_ptr<drawing_image> image_decoder::load_memory(span<const uint8_t> data)
{
    implementation decoder;
    decoder.initialize_factory();
    return decoder.decode_memory(data);
}

vector<uint8_t> image_decoder::encode_ico(const drawing_image &image)
{
    implementation encoder;
    encoder.initialize_factory();
    return encoder.encode_image(image);
}

shared_ptr<drawing_image> image_decoder::load_administrator_shield()
{
    implementation decoder;
    decoder.initialize_factory();
    return decoder.decode_administrator_shield();
}

shared_ptr<drawing_image> image_decoder::render_file_icon(const drawing_image &image, uint32_t size, bool administrator_badge)
{
    implementation decoder;
    decoder.initialize_factory();
    return decoder.render_icon(image, size, administrator_badge);
}