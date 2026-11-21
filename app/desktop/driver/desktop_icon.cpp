#include "desktop_icon.h"
#include <easyvrui.h>
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <limits>
#include <span>
#include <system_error>
#include <utility>
#include <vector>

using namespace std;

shared_ptr<const drawing_image> desktop_icon::load(const filesystem::path &path, span<const uint8_t> data)
{
    static constexpr uint32_t ICON_EDGE = 72u;
    static constexpr uint32_t PIXEL_BYTE_COUNT = 4u;
    error_code file_error;

    if(data.empty() && (path.empty() || !filesystem::is_regular_file(path, file_error)))
    {
        return {};
    }

    HRESULT initialization = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    if(FAILED(initialization) && (initialization != RPC_E_CHANGED_MODE))
    {
        return {};
    }

    class apartment_scope
    {
        private:
            bool initialized;

        public:
            explicit apartment_scope(bool initialized) : initialized(initialized)
            {
            }

            ~apartment_scope()
            {
                if(initialized)
                {
                    CoUninitialize();
                }
            }
    };

    apartment_scope apartment(SUCCEEDED(initialization));
    shared_ptr<const drawing_image> result;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    Microsoft::WRL::ComPtr<IWICStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    Microsoft::WRL::ComPtr<IWICBitmapScaler> scaler;
    Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
    HRESULT status = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()));

    if(SUCCEEDED(status))
    {
        if(data.empty())
        {
            status = factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, decoder.GetAddressOf());
        }
        else
        {
            status = factory->CreateStream(stream.GetAddressOf());

            if(SUCCEEDED(status))
            {
                status = (data.size() <= static_cast<size_t>(numeric_limits<uint32_t>::max())) ? stream->InitializeFromMemory(const_cast<uint8_t *>(data.data()), static_cast<uint32_t>(data.size())) : E_INVALIDARG;
            }

            if(SUCCEEDED(status))
            {
                status = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, decoder.GetAddressOf());
            }
        }
    }

    if(SUCCEEDED(status))
    {
        status = decoder->GetFrame(0u, frame.GetAddressOf());
    }

    uint32_t width = 0u;
    uint32_t height = 0u;

    if(SUCCEEDED(status))
    {
        status = frame->GetSize(&width, &height);
    }

    if(SUCCEEDED(status) && (width > 0u) && (height > 0u))
    {
        double scale = min(1.0, static_cast<double>(ICON_EDGE) / static_cast<double>(max(width, height)));
        uint32_t target_width = max(1u, static_cast<uint32_t>(static_cast<double>(width) * scale));
        uint32_t target_height = max(1u, static_cast<uint32_t>(static_cast<double>(height) * scale));
        status = factory->CreateBitmapScaler(scaler.GetAddressOf());

        if(SUCCEEDED(status))
        {
            status = scaler->Initialize(frame.Get(), target_width, target_height, WICBitmapInterpolationModeFant);
        }

        if(SUCCEEDED(status))
        {
            status = factory->CreateFormatConverter(converter.GetAddressOf());
        }

        if(SUCCEEDED(status))
        {
            status = converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
        }

        if(SUCCEEDED(status))
        {
            uint32_t stride = target_width * PIXEL_BYTE_COUNT;
            vector<uint8_t> pixel_data(static_cast<size_t>(stride) * static_cast<size_t>(target_height));
            status = converter->CopyPixels(nullptr, stride, static_cast<uint32_t>(pixel_data.size()), pixel_data.data());

            if(SUCCEEDED(status))
            {
                result = make_shared<drawing_image>(target_width, target_height, move(pixel_data));
            }
        }
    }

    return result;
}