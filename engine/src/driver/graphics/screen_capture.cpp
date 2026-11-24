#include "screen_capture.h"
#include "screen_pointer.h"
#include "screen_helper_client.h"
#include "graphics_renderer.h"
#include "common/text_encoding.h"
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <windows.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

using namespace std;
using Microsoft::WRL::ComPtr;

class screen_capture::implementation
{
    private:
        struct output_t
        {
            screen_info_t info;
            bool same_adapter = false;
            ComPtr<IDXGIAdapter1> adapter;
            ComPtr<IDXGIOutput1> output;
            ComPtr<ID3D11Device> capture_device;
            ComPtr<ID3D11DeviceContext> capture_context;
            ComPtr<IDXGIOutputDuplication> duplication;
            ComPtr<ID3D11Texture2D> shared_source;
            ComPtr<ID3D11Texture2D> shared_target;
            ComPtr<IDXGIKeyedMutex> source_mutex;
            ComPtr<IDXGIKeyedMutex> target_mutex;
            screen_surface_t surface;
            shared_ptr<void> desktop_texture;
            unique_ptr<screen_pointer> pointer;
            vector<uint8_t> pointer_buffer;
            DXGI_OUTDUPL_POINTER_POSITION pointer_position{};
            uint32_t rotation = DXGI_MODE_ROTATION_IDENTITY;
            bool pointer_shape_available = false;
            bool desktop_available = false;
            bool desktop_changed = false;
            chrono::steady_clock::time_point retry_after{};
            bool shared_pending = false;
        };

        static constexpr uint32_t FIRST_ADAPTER_INDEX = 0u;
        static constexpr uint32_t FIRST_OUTPUT_INDEX = 0u;
        static constexpr uint32_t FRAME_WAIT_MILLISECOND = 0u;
        static constexpr uint32_t MUTEX_WAIT_MILLISECOND = 0u;
        static constexpr uint64_t SOURCE_MUTEX_KEY = 0u;
        static constexpr uint64_t TARGET_MUTEX_KEY = 1u;
        static constexpr uint32_t TEXTURE_MIP_LEVEL_COUNT = 1u;
        static constexpr uint32_t TEXTURE_ARRAY_SIZE = 1u;
        static constexpr uint32_t TEXTURE_SAMPLE_COUNT = 1u;
        static constexpr chrono::milliseconds RETRY_DELAY{250};
        inline static atomic<uint64_t> NEXT_SURFACE_GENERATION{1u};
        uint64_t device_generation;
        ComPtr<ID3D11Device> renderer_device;
        ComPtr<ID3D11DeviceContext> renderer_context;
        ComPtr<IDXGIFactory1> factory;
        LUID renderer_luid{};
        vector<output_t> output_list;

        static shared_ptr<void> share_texture(ComPtr<ID3D11Texture2D> texture)
        {
            return shared_ptr<void>(texture.Detach(), [](void *native)
            {
                static_cast<ID3D11Texture2D *>(native)->Release();
            });
        }

        static void set_unavailable(output_t &item, int32_t error_code)
        {
            item.surface.texture.reset();
            item.desktop_texture.reset();
            item.pointer.reset();
            item.pointer_buffer.clear();
            item.pointer_position = {};
            item.pointer_shape_available = false;
            item.desktop_available = false;
            item.desktop_changed = false;
            item.surface.width = 0u;
            item.surface.height = 0u;
            item.surface.available = false;
            item.surface.error_code = error_code;
            item.shared_pending = false;
            item.duplication.Reset();
            item.shared_source.Reset();
            item.shared_target.Reset();
            item.source_mutex.Reset();
            item.target_mutex.Reset();

            if(((error_code == static_cast<int32_t>(DXGI_ERROR_DEVICE_REMOVED)) || (error_code == static_cast<int32_t>(DXGI_ERROR_DEVICE_RESET))) || (error_code == static_cast<int32_t>(DXGI_ERROR_DEVICE_HUNG)))
            {
                item.capture_context.Reset();
                item.capture_device.Reset();
            }

            item.retry_after = chrono::steady_clock::now() + RETRY_DELAY;
        }

        static bool is_same_adapter(const LUID &left, const LUID &right)
        {
            return (left.HighPart == right.HighPart) && (left.LowPart == right.LowPart);
        }

        static D3D11_TEXTURE2D_DESC get_texture_description(ID3D11Texture2D *texture)
        {
            D3D11_TEXTURE2D_DESC description{};
            texture->GetDesc(&description);
            return description;
        }

        static D3D11_TEXTURE2D_DESC get_target_description(const D3D11_TEXTURE2D_DESC &source)
        {
            D3D11_TEXTURE2D_DESC result{};
            result.Width = source.Width;
            result.Height = source.Height;
            result.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
            result.ArraySize = TEXTURE_ARRAY_SIZE;
            result.Format = source.Format;
            result.SampleDesc.Count = TEXTURE_SAMPLE_COUNT;
            result.Usage = D3D11_USAGE_DEFAULT;
            result.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            return result;
        }

        shared_ptr<void> share_device() const
        {
            renderer_device->AddRef();

            return shared_ptr<void>(renderer_device.Get(), [](void *native)
            {
                static_cast<ID3D11Device *>(native)->Release();
            });
        }

        int32_t update_pointer(output_t &item, const DXGI_OUTDUPL_FRAME_INFO &frame_info)
        {
            // Invisible positions are undefined; retain the previous origin when hiding.

            if(frame_info.LastMouseUpdateTime.QuadPart != 0)
            {
                item.pointer_position.Visible = frame_info.PointerPosition.Visible;

                if(frame_info.PointerPosition.Visible)
                {
                    item.pointer_position.Position = frame_info.PointerPosition.Position;
                }
            }

            if((frame_info.PointerShapeBufferSize == 0u) && (item.pointer_shape_available || !item.pointer_position.Visible))
            {
                return static_cast<int32_t>(S_OK);
            }

            item.pointer_buffer.resize(max(item.pointer_buffer.size(), static_cast<size_t>(frame_info.PointerShapeBufferSize)));
            uint32_t required = 0u;
            DXGI_OUTDUPL_POINTER_SHAPE_INFO description{};
            HRESULT result = item.duplication->GetFramePointerShape(static_cast<uint32_t>(item.pointer_buffer.size()), item.pointer_buffer.empty() ? nullptr : item.pointer_buffer.data(), &required, &description);

            if(result == DXGI_ERROR_MORE_DATA)
            {
                item.pointer_buffer.resize(static_cast<size_t>(required));
                result = item.duplication->GetFramePointerShape(required, item.pointer_buffer.data(), &required, &description);
            }

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            screen_pointer_shape_t shape{description.Type, description.Width, description.Height, description.Pitch, static_cast<int32_t>(description.HotSpot.x), static_cast<int32_t>(description.HotSpot.y)};
            int32_t shape_result = item.pointer->update_shape(shape, item.pointer_buffer);
            item.pointer_shape_available = shape_result == S_OK;
            return shape_result;
        }

        screen_surface_t compose_surface(output_t &item)
        {
            if(!item.desktop_available)
            {
                return item.surface;
            }

            bool changed = false;
            int32_t result = item.pointer->compose_texture(item.desktop_texture, item.surface.texture, static_cast<int32_t>(item.pointer_position.Position.x), static_cast<int32_t>(item.pointer_position.Position.y), item.rotation, item.pointer_position.Visible != FALSE, item.desktop_changed, changed);

            if(result != S_OK)
            {
                set_unavailable(item, result);
                return item.surface;
            }

            item.desktop_changed = false;

            if(changed)
            {
                renderer_context->Flush();
                item.surface.revision++;
            }

            item.surface.available = true;
            item.surface.error_code = 0;
            return item.surface;
        }

        void create_output_list()
        {
            output_list.clear();
            factory.Reset();
            HRESULT result = CreateDXGIFactory1(IID_PPV_ARGS(&factory));

            if(FAILED(result))
            {
                return;
            }

            for(uint32_t adapter_index = FIRST_ADAPTER_INDEX;;adapter_index++)
            {
                ComPtr<IDXGIAdapter1> adapter;
                HRESULT enumeration_result = factory->EnumAdapters1(adapter_index, (&adapter));

                if(enumeration_result == DXGI_ERROR_NOT_FOUND)
                {
                    break;
                }

                if(FAILED(enumeration_result))
                {
                    break;
                }

                DXGI_ADAPTER_DESC1 adapter_description{};

                if(FAILED(adapter->GetDesc1(&adapter_description)))
                {
                    continue;
                }

                for(uint32_t output_index = FIRST_OUTPUT_INDEX;;output_index++)
                {
                    ComPtr<IDXGIOutput> output;
                    enumeration_result = adapter->EnumOutputs(output_index, (&output));

                    if(enumeration_result == DXGI_ERROR_NOT_FOUND)
                    {
                        break;
                    }

                    if(FAILED(enumeration_result))
                    {
                        break;
                    }

                    DXGI_OUTPUT_DESC description{};

                    if(FAILED(output->GetDesc(&description)) || !description.AttachedToDesktop)
                    {
                        continue;
                    }

                    if((description.DesktopCoordinates.right <= description.DesktopCoordinates.left) || (description.DesktopCoordinates.bottom <= description.DesktopCoordinates.top))
                    {
                        continue;
                    }

                    ComPtr<IDXGIOutput1> output1;

                    if(FAILED(output.As(&output1)))
                    {
                        continue;
                    }

                    output_t item;
                    item.info.screen_id = static_cast<uint64_t>(output_list.size());
                    item.info.name = convert_wstr_to_u32str(description.DeviceName);
                    item.info.width = static_cast<size_t>(description.DesktopCoordinates.right - description.DesktopCoordinates.left);
                    item.info.height = static_cast<size_t>(description.DesktopCoordinates.bottom - description.DesktopCoordinates.top);
                    item.info.left = description.DesktopCoordinates.left;
                    item.info.top = description.DesktopCoordinates.top;
                    item.same_adapter = is_same_adapter(adapter_description.AdapterLuid, renderer_luid);
                    item.adapter = adapter;
                    item.output = output1;
                    output_list.push_back(move(item));
                }
            }
        }

        int32_t create_duplication(output_t &item)
        {
            if(item.same_adapter)
            {
                item.capture_device = renderer_device;
                item.capture_context = renderer_context;
            }
            else if(!item.capture_device)
            {
                D3D_FEATURE_LEVEL level{};
                HRESULT result = D3D11CreateDevice(item.adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0u, D3D11_SDK_VERSION, (&item.capture_device), &level, (&item.capture_context));

                if(FAILED(result))
                {
                    return static_cast<int32_t>(result);
                }
            }

            ComPtr<IDXGIOutputDuplication> duplication;
            HRESULT result = item.output->DuplicateOutput(item.capture_device.Get(), (&duplication));

            if(SUCCEEDED(result))
            {
                DXGI_OUTDUPL_DESC description{};
                duplication->GetDesc(&description);
                item.pointer = make_unique<screen_pointer>(share_device());
                item.rotation = description.Rotation;
                item.duplication = move(duplication);
            }

            return static_cast<int32_t>(result);
        }

        int32_t create_local_texture(output_t &item, const D3D11_TEXTURE2D_DESC &description)
        {
            auto target_description = get_target_description(description);
            ComPtr<ID3D11Texture2D> target;
            HRESULT result = renderer_device->CreateTexture2D(&target_description, nullptr, (&target));

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            item.surface.texture = share_texture(move(target));
            ComPtr<ID3D11Texture2D> desktop;
            result = renderer_device->CreateTexture2D(&target_description, nullptr, (&desktop));

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            item.desktop_texture = share_texture(move(desktop));
            item.desktop_available = false;
            item.desktop_changed = false;
            item.surface.width = static_cast<size_t>(description.Width);
            item.surface.height = static_cast<size_t>(description.Height);
            item.surface.generation = NEXT_SURFACE_GENERATION.fetch_add(1u);
            return static_cast<int32_t>(S_OK);
        }

        int32_t create_shared_texture(output_t &item, const D3D11_TEXTURE2D_DESC &description)
        {
            auto shared_description = get_target_description(description);
            shared_description.MiscFlags = D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;
            HRESULT result = item.capture_device->CreateTexture2D(&shared_description, nullptr, (&item.shared_source));

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            ComPtr<IDXGIResource1> resource;
            result = item.shared_source.As(&resource);

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            HANDLE handle = nullptr;
            result = resource->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &handle);

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            ComPtr<ID3D11Device1> renderer_device1;
            result = renderer_device.As(&renderer_device1);

            if(SUCCEEDED(result))
            {
                result = renderer_device1->OpenSharedResource1(handle, IID_PPV_ARGS(&item.shared_target));
            }

            CloseHandle(handle);

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            result = item.shared_source.As(&item.source_mutex);

            if(SUCCEEDED(result))
            {
                result = item.shared_target.As(&item.target_mutex);
            }

            return static_cast<int32_t>(result);
        }

        int32_t prepare_texture(output_t &item, const D3D11_TEXTURE2D_DESC &description)
        {
            if(((item.surface.width == static_cast<size_t>(description.Width)) && (item.surface.height == static_cast<size_t>(description.Height))) && item.surface.texture)
            {
                return static_cast<int32_t>(S_OK);
            }

            item.surface.texture.reset();
            item.shared_source.Reset();
            item.shared_target.Reset();
            item.source_mutex.Reset();
            item.target_mutex.Reset();
            int32_t result = create_local_texture(item, description);

            if((result >= 0) && !item.same_adapter)
            {
                result = create_shared_texture(item, description);
            }

            return result;
        }

        int32_t copy_shared_texture(output_t &item)
        {
            HRESULT result = item.target_mutex->AcquireSync(TARGET_MUTEX_KEY, MUTEX_WAIT_MILLISECOND);

            if(result == WAIT_TIMEOUT)
            {
                return static_cast<int32_t>(result);
            }

            if(result != S_OK)
            {
                return static_cast<int32_t>(result);
            }

            renderer_context->CopyResource(static_cast<ID3D11Texture2D *>(item.desktop_texture.get()), item.shared_target.Get());
            renderer_context->Flush();
            result = item.target_mutex->ReleaseSync(SOURCE_MUTEX_KEY);

            if(SUCCEEDED(result))
            {
                item.shared_pending = false;
                item.desktop_changed = true;
                item.desktop_available = true;
            }

            return static_cast<int32_t>(result);
        }

        int32_t copy_frame(output_t &item, ID3D11Texture2D *source)
        {
            if(item.same_adapter)
            {
                renderer_context->CopyResource(static_cast<ID3D11Texture2D *>(item.desktop_texture.get()), source);
                renderer_context->Flush();
                item.desktop_changed = true;
                item.desktop_available = true;
                return static_cast<int32_t>(S_OK);
            }

            HRESULT result = item.source_mutex->AcquireSync(SOURCE_MUTEX_KEY, MUTEX_WAIT_MILLISECOND);

            if(result != S_OK)
            {
                return static_cast<int32_t>(result);
            }

            item.capture_context->CopyResource(item.shared_source.Get(), source);
            item.capture_context->Flush();
            result = item.source_mutex->ReleaseSync(TARGET_MUTEX_KEY);

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            item.shared_pending = true;
            return copy_shared_texture(item);
        }

    public:
        implementation(const shared_ptr<void> &device, uint64_t generation) : device_generation(generation)
        {
            renderer_device = static_cast<ID3D11Device *>(device.get());
            renderer_device->GetImmediateContext(&renderer_context);
            ComPtr<IDXGIDevice> dxgi_device;

            if(SUCCEEDED(renderer_device.As(&dxgi_device)))
            {
                ComPtr<IDXGIAdapter> adapter;

                if(SUCCEEDED(dxgi_device->GetAdapter(&adapter)))
                {
                    DXGI_ADAPTER_DESC description{};

                    if(SUCCEEDED(adapter->GetDesc(&description)))
                    {
                        renderer_luid = description.AdapterLuid;
                    }
                }
            }

            create_output_list();
        }

        uint64_t get_device_generation() const
        {
            return device_generation;
        }

        vector<screen_info_t> get_screen_list() const
        {
            vector<screen_info_t> result;
            result.reserve(output_list.size());

            for(const auto &item : output_list)
            {
                result.push_back(item.info);
            }

            return result;
        }

        void refresh_screen_list()
        {
            create_output_list();
        }

        void release_screen(uint64_t screen_id)
        {
            if(screen_id < static_cast<uint64_t>(output_list.size()))
            {
                auto &item = output_list[static_cast<size_t>(screen_id)];
                set_unavailable(item, 0);
                item.capture_context.Reset();
                item.capture_device.Reset();
                vector<uint8_t>{}.swap(item.pointer_buffer);
                item.retry_after = {};
            }
        }

        screen_surface_t capture_screen(uint64_t screen_id)
        {
            if(screen_id >= static_cast<uint64_t>(output_list.size()))
            {
                return {};
            }

            auto &item = output_list[static_cast<size_t>(screen_id)];

            if(!item.duplication)
            {
                if(chrono::steady_clock::now() < item.retry_after)
                {
                    return item.surface;
                }

                int32_t result = create_duplication(item);

                if(result != S_OK)
                {
                    set_unavailable(item, result);
                    return item.surface;
                }
            }

            if(item.shared_pending)
            {
                int32_t result = copy_shared_texture(item);

                if(result == static_cast<int32_t>(WAIT_TIMEOUT))
                {
                    return item.surface;
                }

                if(result != S_OK)
                {
                    set_unavailable(item, result);
                    return item.surface;
                }
            }

            DXGI_OUTDUPL_FRAME_INFO frame_info{};
            ComPtr<IDXGIResource> resource;
            HRESULT result = item.duplication->AcquireNextFrame(FRAME_WAIT_MILLISECOND, &frame_info, (&resource));

            if(result == DXGI_ERROR_WAIT_TIMEOUT)
            {
                return compose_surface(item);
            }

            if(result == DXGI_ERROR_ACCESS_LOST)
            {
                set_unavailable(item, static_cast<int32_t>(result));
                screen_surface_t unavailable = item.surface;
                create_output_list();
                return unavailable;
            }

            if(FAILED(result))
            {
                set_unavailable(item, static_cast<int32_t>(result));
                return item.surface;
            }

            int32_t copy_result = static_cast<int32_t>(S_OK);

            try
            {
                copy_result = update_pointer(item, frame_info);

                if((copy_result == S_OK) && ((frame_info.LastPresentTime.QuadPart != 0) || !item.desktop_available))
                {
                    ComPtr<ID3D11Texture2D> source;
                    result = resource.As(&source);

                    if(SUCCEEDED(result))
                    {
                        auto description = get_texture_description(source.Get());
                        copy_result = prepare_texture(item, description);

                        if(copy_result >= 0)
                        {
                            copy_result = copy_frame(item, source.Get());
                        }
                    }
                    else
                    {
                        copy_result = static_cast<int32_t>(result);
                    }
                }
            }
            catch(...)
            {
                item.duplication->ReleaseFrame();
                set_unavailable(item, static_cast<int32_t>(E_FAIL));
                throw;
            }

            result = item.duplication->ReleaseFrame();

            if((copy_result != S_OK) && (copy_result != static_cast<int32_t>(WAIT_TIMEOUT)))
            {
                set_unavailable(item, copy_result);
                return item.surface;
            }

            if(result == DXGI_ERROR_ACCESS_LOST)
            {
                set_unavailable(item, static_cast<int32_t>(result));
                screen_surface_t unavailable = item.surface;
                create_output_list();
                return unavailable;
            }

            if(FAILED(result))
            {
                set_unavailable(item, static_cast<int32_t>(result));
            }

            return compose_surface(item);
        }
};

screen_capture::screen_capture(graphics_renderer &renderer) : renderer(renderer)
{
    if(screen_helper_client::get_configured())
    {
        helper = make_unique<screen_helper_client>(renderer.get_capture_device());
        helper_device_generation = renderer.get_device_generation();
    }
    else
    {
        state = make_unique<implementation>(renderer.get_capture_device(), renderer.get_device_generation());
    }
}

screen_capture::~screen_capture() = default;

vector<screen_info_t> screen_capture::get_screen_list() const
{
    return helper ? helper->get_screen_list() : state->get_screen_list();
}

void screen_capture::refresh_screen_list()
{
    helper ? helper->refresh_screen_list() : state->refresh_screen_list();
}

void screen_capture::release_screen(uint64_t screen_id)
{
    helper ? helper->release_screen(screen_id) : state->release_screen(screen_id);
}

screen_surface_t screen_capture::capture_screen(uint64_t screen_id)
{
    if(helper)
    {
        if(helper_device_generation != renderer.get_device_generation())
        {
            helper->set_device(renderer.get_capture_device());
            helper_device_generation = renderer.get_device_generation();
        }

        return helper->capture_screen(screen_id);
    }

    if(state->get_device_generation() != renderer.get_device_generation())
    {
        state = make_unique<implementation>(renderer.get_capture_device(), renderer.get_device_generation());
    }

    return state->capture_screen(screen_id);
}

bool screen_capture::get_helper_active() const
{
    return static_cast<bool>(helper);
}

bool screen_capture::send_pointer(uint64_t screen_id, double horizontal, double vertical, string_view action, int64_t steps, bool horizontal_scroll)
{
    return helper && helper->inject_pointer(screen_id, horizontal, vertical, action, steps, horizontal_scroll);
}

bool screen_capture::send_keyboard(uint64_t screen_id, const desktop_keyboard_command_t &command, string_view value)
{
    return helper && helper->inject_keyboard(screen_id, command, value);
}