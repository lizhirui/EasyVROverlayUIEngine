#include "vr_screenshot.h"
#include "common/error.h"
#include "driver/graphics/graphics_error.h"
#include "driver/graphics/graphics_renderer.h"
#include <openvr.h>
#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace std;

class vr_screenshot::implementation
{
    private:
        static constexpr chrono::seconds READBACK_TIMEOUT{2};
        static constexpr size_t PIXEL_BYTE_COUNT = 4u;
        shared_ptr<void> device_owner;
        ID3D11Device *device;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
        ID3D11ShaderResourceView *mirror = nullptr;
        release_t release;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> resolved;
        Microsoft::WRL::ComPtr<ID3D11Query> completed;
        uint64_t generation;
        chrono::steady_clock::time_point started;
        uint32_t width = 0u;
        uint32_t height = 0u;
        bool rgba_order = false;
        bool pending = false;

        static void require_success(HRESULT result)
        {
            if(FAILED(result))
            {
                throw graphics_error(static_cast<int32_t>(result), "screenshot GPU readback", "capture");
            }
        }

        void prepare_staging(const D3D11_TEXTURE2D_DESC &source, DXGI_FORMAT format)
        {
            D3D11_TEXTURE2D_DESC descriptor = source;
            descriptor.MipLevels = 1u;
            descriptor.ArraySize = 1u;
            descriptor.Format = format;
            descriptor.SampleDesc.Count = 1u;
            descriptor.SampleDesc.Quality = 0u;
            descriptor.Usage = D3D11_USAGE_STAGING;
            descriptor.BindFlags = 0u;
            descriptor.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            descriptor.MiscFlags = 0u;
            staging.Reset();
            resolved.Reset();
            completed.Reset();
            require_success(device->CreateTexture2D(&descriptor, nullptr, (&staging)));

            if(source.SampleDesc.Count > 1u)
            {
                descriptor.Usage = D3D11_USAGE_DEFAULT;
                descriptor.CPUAccessFlags = 0u;
                require_success(device->CreateTexture2D(&descriptor, nullptr, (&resolved)));
            }

            D3D11_QUERY_DESC query{D3D11_QUERY_EVENT, 0u};
            require_success(device->CreateQuery(&query, (&completed)));
        }

    public:
        implementation(shared_ptr<void> device, uint64_t generation, const acquire_t &acquire, release_t release) : device_owner(move(device)), device(static_cast<ID3D11Device *>(device_owner.get())), release(move(release)), generation(generation)
        {
            REQUIRE(this->device != nullptr, error_key_t::screenshot_capture_failed);
            this->device->GetImmediateContext(&context);
            mirror = static_cast<ID3D11ShaderResourceView *>(acquire(this->device));
            REQUIRE(mirror != nullptr, error_key_t::screenshot_capture_failed);
        }

        ~implementation()
        {
            cancel_capture();
            context.Reset();

            if(mirror != nullptr)
            {
                release(mirror);
                mirror = nullptr;
            }
        }

        uint64_t get_generation() const
        {
            return generation;
        }

        bool get_pending() const
        {
            return pending;
        }

        void cancel_capture()
        {
            pending = false;
            completed.Reset();
            resolved.Reset();
            staging.Reset();
        }

        void begin_capture(chrono::steady_clock::time_point now)
        {
            D3D11_SHADER_RESOURCE_VIEW_DESC view{};
            mirror->GetDesc(&view);
            REQUIRE((view.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2D) || (view.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2DMS), error_key_t::screenshot_capture_failed);
            DXGI_FORMAT format = view.Format;
            bool bgra = (format == DXGI_FORMAT_B8G8R8A8_UNORM) || (format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
            bool bgrx = (format == DXGI_FORMAT_B8G8R8X8_UNORM) || (format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB);
            rgba_order = (format == DXGI_FORMAT_R8G8B8A8_UNORM) || (format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
            REQUIRE((bgra || bgrx) || rgba_order, error_key_t::screenshot_capture_failed, to_string(static_cast<uint32_t>(format)));
            Microsoft::WRL::ComPtr<ID3D11Resource> resource;
            mirror->GetResource(&resource);
            Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
            require_success(resource.As(&source));
            D3D11_TEXTURE2D_DESC descriptor{};
            source->GetDesc(&descriptor);
            uint32_t mip = (view.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2D) ? view.Texture2D.MostDetailedMip : 0u;
            REQUIRE((mip < descriptor.MipLevels) && (mip < static_cast<uint32_t>(numeric_limits<uint32_t>::digits)), error_key_t::screenshot_capture_failed);
            descriptor.Width = max(1u, descriptor.Width >> mip);
            descriptor.Height = max(1u, descriptor.Height >> mip);
            width = descriptor.Width;
            height = descriptor.Height;
            REQUIRE((width > 0u) && (height > 0u), error_key_t::invalid_texture_size);
            REQUIRE(static_cast<uint64_t>(width) <= ((static_cast<uint64_t>(numeric_limits<size_t>::max()) / PIXEL_BYTE_COUNT) / static_cast<uint64_t>(height)), error_key_t::texture_address_range);
            prepare_staging(descriptor, format);

            if(resolved)
            {
                context->ResolveSubresource(resolved.Get(), 0u, source.Get(), mip, format);
                context->CopyResource(staging.Get(), resolved.Get());
            }
            else
            {
                context->CopySubresourceRegion(staging.Get(), 0u, 0u, 0u, 0u, source.Get(), mip, nullptr);
            }

            context->End(completed.Get());
            context->Flush();
            started = now;
            pending = true;
        }

        optional<screenshot_image_t> poll_image(chrono::steady_clock::time_point now)
        {
            if(!pending)
            {
                return {};
            }

            REQUIRE((now - started) < READBACK_TIMEOUT, error_key_t::screenshot_capture_timeout);
            HRESULT ready = context->GetData(completed.Get(), nullptr, 0u, D3D11_ASYNC_GETDATA_DONOTFLUSH);
            require_success(ready);

            if(ready == S_FALSE)
            {
                return {};
            }

            size_t stride = static_cast<size_t>(width) * PIXEL_BYTE_COUNT;
            screenshot_image_t result{width, height, vector<uint8_t>(stride * static_cast<size_t>(height))};
            D3D11_MAPPED_SUBRESOURCE mapped{};
            HRESULT status = context->Map(staging.Get(), 0u, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);

            if(status == DXGI_ERROR_WAS_STILL_DRAWING)
            {
                return {};
            }

            require_success(status);

            if((mapped.pData == nullptr) || (static_cast<size_t>(mapped.RowPitch) < stride))
            {
                context->Unmap(staging.Get(), 0u);
                fail(error_key_t::screenshot_capture_failed);
            }

            auto begin = static_cast<const uint8_t *>(mapped.pData);

            for(size_t row = 0u;row < static_cast<size_t>(height);row++)
            {
                auto input = begin + (row * static_cast<size_t>(mapped.RowPitch));
                auto output = result.bgra_data.data() + (row * stride);

                for(size_t offset = 0u;offset < stride;offset += PIXEL_BYTE_COUNT)
                {
                    output[offset] = input[(offset + (rgba_order ? size_t{2u} : size_t{0u}))];
                    output[(offset + size_t{1u})] = input[(offset + size_t{1u})];
                    output[(offset + size_t{2u})] = input[(offset + (rgba_order ? size_t{0u} : size_t{2u}))];
                    output[(offset + size_t{3u})] = numeric_limits<uint8_t>::max();
                }
            }

            context->Unmap(staging.Get(), 0u);
            cancel_capture();
            return result;
        }
};

void *vr_screenshot::acquire_mirror_texture(void *device)
{
    auto compositor = vr::VRCompositor();
    REQUIRE(compositor != nullptr, error_key_t::screenshot_capture_failed);
    void *texture = nullptr;
    auto result = compositor->GetMirrorTextureD3D11(vr::Eye_Left, device, &texture);

    if((result != vr::VRCompositorError_None) && (texture != nullptr))
    {
        compositor->ReleaseMirrorTextureD3D11(texture);
        texture = nullptr;
    }

    REQUIRE(result == vr::VRCompositorError_None, error_key_t::screenshot_capture_failed, to_string(static_cast<int32_t>(result)));
    return texture;
}

void vr_screenshot::release_mirror_texture(void *texture)
{
    if(auto compositor = vr::VRCompositor(); compositor != nullptr)
    {
        compositor->ReleaseMirrorTextureD3D11(texture);
    }
}

vr_screenshot::vr_screenshot(graphics_renderer &renderer, acquire_t acquire, release_t release) : renderer(renderer), acquire(move(acquire)), release(move(release))
{
}

vr_screenshot::vr_screenshot(graphics_renderer &renderer) : vr_screenshot(renderer, acquire_mirror_texture, release_mirror_texture)
{
}

vr_screenshot::~vr_screenshot() = default;

void vr_screenshot::request_capture()
{
    requested = true;
}

void vr_screenshot::cancel_capture()
{
    requested = false;

    if(state)
    {
        state->cancel_capture();
    }
}

void vr_screenshot::discard_outdated_device(uint64_t generation)
{
    if(state && (state->get_generation() != generation))
    {
        requested = requested || state->get_pending();
        state.reset();
    }
}

optional<screenshot_image_t> vr_screenshot::update(chrono::steady_clock::time_point now)
{
    discard_outdated_device(renderer.get_device_generation());

    if(!state && requested)
    {
        state = make_unique<implementation>(renderer.get_capture_device(), renderer.get_device_generation(), acquire, release);
    }

    if(!state)
    {
        return {};
    }

    if(requested && !state->get_pending())
    {
        requested = false;
        state->begin_capture(now);
    }

    return state->poll_image(now);
}