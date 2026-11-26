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
        static constexpr uint32_t INITIAL_MIRROR_RETRY_COUNT = 5u;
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
        uint32_t mirror_retry_count = INITIAL_MIRROR_RETRY_COUNT;
        screenshot_target_t pending = screenshot_target_t::none;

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
        implementation(shared_ptr<void> device, uint64_t generation, release_t release) : device_owner(move(device)), device(static_cast<ID3D11Device *>(device_owner.get())), release(move(release)), generation(generation)
        {
            REQUIRE(this->device != nullptr, error_key_t::screenshot_capture_failed);
            this->device->GetImmediateContext(&context);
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

        screenshot_target_t get_pending() const
        {
            return pending;
        }

        bool should_retry_mirror(const screenshot_image_t &image)
        {
            if((image.target != screenshot_target_t::global) || (mirror_retry_count == 0u))
            {
                return false;
            }

            // A newly opened shared texture can have dimensions before the compositor fills its pixels.

            for(size_t offset = 0u;offset < image.bgra_data.size();offset += PIXEL_BYTE_COUNT)
            {
                if(((image.bgra_data[offset] != 0u) || (image.bgra_data[offset + size_t{1u}] != 0u)) || (image.bgra_data[offset + size_t{2u}] != 0u))
                {
                    mirror_retry_count = 0u;
                    return false;
                }
            }

            mirror_retry_count--;
            return true;
        }

        void cancel_capture()
        {
            pending = screenshot_target_t::none;
            completed.Reset();
            resolved.Reset();
            staging.Reset();
        }

        void begin_capture(chrono::steady_clock::time_point now, const acquire_t &acquire, const shared_ptr<void> &texture)
        {
            Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
            D3D11_TEXTURE2D_DESC descriptor{};
            DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
            uint32_t mip = 0u;

            if(texture)
            {
                source = static_cast<ID3D11Texture2D *>(texture.get());
                source->GetDesc(&descriptor);
                format = descriptor.Format;
            }
            else
            {
                if(mirror == nullptr)
                {
                    mirror = static_cast<ID3D11ShaderResourceView *>(acquire(device));
                    REQUIRE(mirror != nullptr, error_key_t::screenshot_capture_failed);
                }

                D3D11_SHADER_RESOURCE_VIEW_DESC view{};
                mirror->GetDesc(&view);
                REQUIRE((view.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2D) || (view.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2DMS), error_key_t::screenshot_capture_failed);
                format = view.Format;
                mip = (view.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2D) ? view.Texture2D.MostDetailedMip : 0u;
                Microsoft::WRL::ComPtr<ID3D11Resource> resource;
                mirror->GetResource(&resource);
                require_success(resource.As(&source));
                source->GetDesc(&descriptor);
            }

            bool bgra = (format == DXGI_FORMAT_B8G8R8A8_UNORM) || (format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
            bool bgrx = (format == DXGI_FORMAT_B8G8R8X8_UNORM) || (format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB);
            rgba_order = (format == DXGI_FORMAT_R8G8B8A8_UNORM) || (format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
            REQUIRE((bgra || bgrx) || rgba_order, error_key_t::screenshot_capture_failed, to_string(static_cast<uint32_t>(format)));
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
            pending = texture ? screenshot_target_t::window : screenshot_target_t::global;
        }

        optional<screenshot_image_t> poll_image(chrono::steady_clock::time_point now)
        {
            if(pending == screenshot_target_t::none)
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
            screenshot_image_t result{width, height, vector<uint8_t>(stride * static_cast<size_t>(height)), pending};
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
    requested = screenshot_target_t::global;
    requested_texture.reset();
    next_global_capture = {};
}

void vr_screenshot::request_window_capture(shared_ptr<void> texture)
{
    if(texture)
    {
        requested = screenshot_target_t::window;
        requested_texture = move(texture);
        requested_device_generation = renderer.get_device_generation();
    }
}

bool vr_screenshot::get_global_capture_pending() const
{
    return (requested == screenshot_target_t::global) || (state && (state->get_pending() == screenshot_target_t::global));
}

void vr_screenshot::cancel_capture()
{
    requested = screenshot_target_t::none;
    requested_texture.reset();
    next_global_capture = {};

    if(state)
    {
        state->cancel_capture();
    }
}

void vr_screenshot::discard_outdated_device(uint64_t generation)
{
    if((requested == screenshot_target_t::window) && (requested_device_generation != generation))
    {
        requested = screenshot_target_t::none;
        requested_texture.reset();
    }

    if(state && (state->get_generation() != generation))
    {
        if((requested == screenshot_target_t::none) && (state->get_pending() == screenshot_target_t::global))
        {
            requested = screenshot_target_t::global;
        }

        state.reset();
        next_global_capture = {};
    }
}

optional<screenshot_image_t> vr_screenshot::update(chrono::steady_clock::time_point now)
{
    uint64_t generation = renderer.get_device_generation();
    discard_outdated_device(generation);

    if(!state && (requested != screenshot_target_t::none))
    {
        auto device = renderer.get_capture_device();

        if(device)
        {
            state = make_unique<implementation>(device, generation, release);
        }
    }

    if(!state)
    {
        return {};
    }

    if(((requested != screenshot_target_t::none) && (state->get_pending() == screenshot_target_t::none)) && ((requested != screenshot_target_t::global) || (now >= next_global_capture)))
    {
        requested = screenshot_target_t::none;
        state->begin_capture(now, acquire, exchange(requested_texture, {}));
    }

    auto image = state->poll_image(now);

    if(image && state->should_retry_mirror(*image))
    {
        if(requested == screenshot_target_t::none)
        {
            static constexpr chrono::milliseconds MIRROR_RETRY_INTERVAL{20};
            requested = screenshot_target_t::global;
            next_global_capture = now + MIRROR_RETRY_INTERVAL;
        }

        return {};
    }

    return image;
}