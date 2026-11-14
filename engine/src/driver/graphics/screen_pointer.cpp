#include "screen_pointer.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <algorithm>
#include <utility>

using namespace std;
using Microsoft::WRL::ComPtr;

class screen_pointer::implementation
{
    private:
        struct rectangle_t
        {
            int32_t left = 0;
            int32_t top = 0;
            int32_t right = 0;
            int32_t bottom = 0;
        };

        struct parameter_t
        {
            int32_t left;
            int32_t top;
            uint32_t type;
            uint32_t rotation;
            uint32_t width;
            uint32_t height;
            uint32_t padding_x;
            uint32_t padding_y;
        };

        static constexpr uint32_t PIXEL_BYTE_COUNT = 4u;
        static constexpr uint32_t BYTE_MAX = 255u;
        static constexpr uint32_t BIT_PER_BYTE = 8u;
        static constexpr uint32_t FIRST_BIT_MASK = 0x80u;
        static constexpr char SHADER_SOURCE[] =
        "cbuffer Parameter : register(b0) { int2 origin; uint type; uint rotation; uint2 size; uint2 padding; };"
        "Texture2D<float4> desktop : register(t0); Texture2D<uint4> shape : register(t1);"
        "float4 draw_vertex(uint id : SV_VertexID) : SV_Position {"
        "float2 p = float2((id << 1) & 2, id & 2); return float4(p * float2(2,-2) + float2(-1,1),0,1); }"
        "float4 draw_pixel(float4 position : SV_Position) : SV_Target {"
        "int2 p = int2(position.xy); int2 q = p;"
        "if(rotation == 2) q = int2(size.y - 1 - p.y, p.x);"
        "else if(rotation == 3) q = int2(size.x - 1 - p.x, size.y - 1 - p.y);"
        "else if(rotation == 4) q = int2(p.y, size.x - 1 - p.x);"
        "uint4 c = shape.Load(int3(q - origin,0)); float4 d = desktop.Load(int3(p,0));"
        "if(type == 2) return float4(lerp(d.rgb, float3(c.bgr) / 255.0, float(c.a) / 255.0),1);"
        "uint3 b = uint3(round(saturate(d.rgb) * 255.0));"
        "uint3 value = type == 1 ? ((b & c.aaa) ^ c.bgr) : (c.a == 0 ? c.bgr : (b ^ c.bgr));"
        "return float4(float3(value) / 255.0,1); }";
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<ID3D11DeviceContext> deferred_context;
        ComPtr<ID3D11VertexShader> vertex_shader;
        ComPtr<ID3D11PixelShader> pixel_shader;
        ComPtr<ID3D11Buffer> parameter_buffer;
        ComPtr<ID3D11ShaderResourceView> shape_view;
        ComPtr<ID3D11ShaderResourceView> desktop_view;
        ComPtr<ID3D11RenderTargetView> target_view;
        shared_ptr<void> cached_desktop;
        shared_ptr<void> cached_target;
        screen_pointer_shape_t shape;
        rectangle_t previous_rectangle;
        int32_t previous_left = 0;
        int32_t previous_top = 0;
        uint32_t previous_rotation = 0u;
        bool shape_changed = false;
        bool was_visible = false;

        static bool is_empty(const rectangle_t &rectangle)
        {
            return (rectangle.right <= rectangle.left) || (rectangle.bottom <= rectangle.top);
        }

        HRESULT create_pipeline()
        {
            if(pixel_shader)
            {
                return S_OK;
            }

            ComPtr<ID3DBlob> vertex_code;
            ComPtr<ID3DBlob> pixel_code;
            HRESULT result = D3DCompile(SHADER_SOURCE, sizeof(SHADER_SOURCE) - 1u, nullptr, nullptr, nullptr, "draw_vertex", "vs_4_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0u, (&vertex_code), nullptr);

            if(SUCCEEDED(result))
            {
                result = D3DCompile(SHADER_SOURCE, sizeof(SHADER_SOURCE) - 1u, nullptr, nullptr, nullptr, "draw_pixel", "ps_4_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0u, (&pixel_code), nullptr);
            }

            if(SUCCEEDED(result))
            {
                result = device->CreateDeferredContext(0u, (&deferred_context));
            }

            if(SUCCEEDED(result))
            {
                result = device->CreateVertexShader(vertex_code->GetBufferPointer(), vertex_code->GetBufferSize(), nullptr, (&vertex_shader));
            }

            D3D11_BUFFER_DESC description{};
            description.ByteWidth = static_cast<uint32_t>(sizeof(parameter_t));
            description.Usage = D3D11_USAGE_DEFAULT;
            description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

            if(SUCCEEDED(result))
            {
                result = device->CreateBuffer(&description, nullptr, (&parameter_buffer));
            }

            if(SUCCEEDED(result))
            {
                result = device->CreatePixelShader(pixel_code->GetBufferPointer(), pixel_code->GetBufferSize(), nullptr, (&pixel_shader));
            }

            return result;
        }

        HRESULT prepare_view(const shared_ptr<void> &desktop, const shared_ptr<void> &target)
        {
            if((cached_desktop == desktop) && (cached_target == target))
            {
                return S_OK;
            }

            desktop_view.Reset();
            target_view.Reset();
            cached_desktop.reset();
            cached_target.reset();
            HRESULT result = device->CreateShaderResourceView(static_cast<ID3D11Texture2D *>(desktop.get()), nullptr, (&desktop_view));

            if(SUCCEEDED(result))
            {
                result = device->CreateRenderTargetView(static_cast<ID3D11Texture2D *>(target.get()), nullptr, (&target_view));
            }

            if(SUCCEEDED(result))
            {
                cached_desktop = desktop;
                cached_target = target;
                previous_rectangle = {};
                was_visible = false;
            }

            return result;
        }

        rectangle_t get_rectangle(int32_t left, int32_t top, uint32_t rotation, uint32_t width, uint32_t height) const
        {
            // Transform the desktop-oriented cursor bounds into the unrotated DXGI texture.
            int64_t x = static_cast<int64_t>(left);
            int64_t y = static_cast<int64_t>(top);
            int64_t w = static_cast<int64_t>(shape.width);
            int64_t h = static_cast<int64_t>(shape.height);
            int64_t native_width = static_cast<int64_t>(width);
            int64_t native_height = static_cast<int64_t>(height);
            int64_t right = x + w;
            int64_t bottom = y + h;

            if(rotation == DXGI_MODE_ROTATION_ROTATE90)
            {
                x = static_cast<int64_t>(top);
                y = native_height - right;
                right = x + h;
                bottom = y + w;
            }
            else if(rotation == DXGI_MODE_ROTATION_ROTATE180)
            {
                x = native_width - right;
                y = native_height - bottom;
                right = x + w;
                bottom = y + h;
            }
            else if(rotation == DXGI_MODE_ROTATION_ROTATE270)
            {
                x = native_width - bottom;
                y = static_cast<int64_t>(left);
                right = x + h;
                bottom = y + w;
            }

            return rectangle_t{static_cast<int32_t>(clamp(x, int64_t{0}, native_width)), static_cast<int32_t>(clamp(y, int64_t{0}, native_height)), static_cast<int32_t>(clamp(right, int64_t{0}, native_width)), static_cast<int32_t>(clamp(bottom, int64_t{0}, native_height))};
        }

    public:
        explicit implementation(const shared_ptr<void> &native_device)
        {
            device = static_cast<ID3D11Device *>(native_device.get());
            device->GetImmediateContext(&context);
        }

        int32_t update_shape(const screen_pointer_shape_t &description, const vector<uint8_t> &data)
        {
            bool monochrome = description.type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME;

            if(((description.type != DXGI_OUTDUPL_POINTER_SHAPE_TYPE_COLOR) && (description.type != DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MASKED_COLOR)) && !monochrome)
            {
                return static_cast<int32_t>(E_INVALIDARG);
            }

            uint32_t height = monochrome ? (description.height / 2u) : description.height;
            uint64_t row_size = monochrome ? ((static_cast<uint64_t>(description.width) + 7u) / static_cast<uint64_t>(BIT_PER_BYTE)) : (static_cast<uint64_t>(description.width) * static_cast<uint64_t>(PIXEL_BYTE_COUNT));
            uint64_t byte_count = static_cast<uint64_t>(description.pitch) * static_cast<uint64_t>(description.height);

            if((((description.width == 0u) || (height == 0u)) || (monochrome && ((description.height % 2u) != 0u))) || (((row_size > static_cast<uint64_t>(description.pitch)) || (byte_count > static_cast<uint64_t>(data.size()))) || ((description.width > static_cast<uint32_t>(D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)) || (height > static_cast<uint32_t>(D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)))))
            {
                return static_cast<int32_t>(E_INVALIDARG);
            }

            vector<uint8_t> expanded;
            const uint8_t *pixel_data = data.data();
            uint32_t pitch = description.pitch;

            if(monochrome)
            {
                pitch = description.width * PIXEL_BYTE_COUNT;
                expanded.resize(static_cast<size_t>(pitch) * static_cast<size_t>(height));

                for(uint32_t y = 0u;y < height;y++)
                {
                    for(uint32_t x = 0u;x < description.width;x++)
                    {
                        size_t source = (static_cast<size_t>(y) * static_cast<size_t>(description.pitch)) + static_cast<size_t>(x / BIT_PER_BYTE);
                        uint8_t mask = static_cast<uint8_t>(FIRST_BIT_MASK >> (x % BIT_PER_BYTE));
                        uint8_t and_value = ((data[source] & mask) != 0u) ? static_cast<uint8_t>(BYTE_MAX) : uint8_t{0};
                        uint8_t xor_value = ((data[source + (static_cast<size_t>(height) * static_cast<size_t>(description.pitch))] & mask) != 0u) ? static_cast<uint8_t>(BYTE_MAX) : uint8_t{0};
                        size_t destination = (static_cast<size_t>(y) * static_cast<size_t>(pitch)) + (static_cast<size_t>(x) * static_cast<size_t>(PIXEL_BYTE_COUNT));
                        expanded[destination] = xor_value;
                        expanded[destination + 1u] = xor_value;
                        expanded[destination + 2u] = xor_value;
                        expanded[destination + 3u] = and_value;
                    }
                }

                pixel_data = expanded.data();
            }

            D3D11_TEXTURE2D_DESC texture_description{};
            texture_description.Width = description.width;
            texture_description.Height = height;
            texture_description.MipLevels = 1u;
            texture_description.ArraySize = 1u;
            texture_description.Format = DXGI_FORMAT_R8G8B8A8_UINT;
            texture_description.SampleDesc.Count = 1u;
            texture_description.Usage = D3D11_USAGE_IMMUTABLE;
            texture_description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA initial{pixel_data, pitch, 0u};
            ComPtr<ID3D11Texture2D> texture;
            ComPtr<ID3D11ShaderResourceView> view;
            HRESULT result = device->CreateTexture2D(&texture_description, &initial, (&texture));

            if(SUCCEEDED(result))
            {
                result = device->CreateShaderResourceView(texture.Get(), nullptr, (&view));
            }

            if(SUCCEEDED(result))
            {
                shape = description;
                shape.height = height;
                shape_view = move(view);
                shape_changed = true;
            }

            return static_cast<int32_t>(result);
        }

        int32_t compose_texture(const shared_ptr<void> &desktop, const shared_ptr<void> &target, int32_t left, int32_t top, uint32_t rotation, bool visible, bool desktop_changed, bool &changed)
        {
            changed = false;

            if((!desktop || !target) || (desktop == target))
            {
                return static_cast<int32_t>(E_INVALIDARG);
            }

            visible = visible && static_cast<bool>(shape_view);
            bool resource_changed = (cached_desktop != desktop) || (cached_target != target);

            if((((!desktop_changed && !resource_changed) && !shape_changed) && (visible == was_visible)) && (!visible || (((left == previous_left) && (top == previous_top)) && (rotation == previous_rotation))))
            {
                return static_cast<int32_t>(S_OK);
            }

            D3D11_TEXTURE2D_DESC description{};
            static_cast<ID3D11Texture2D *>(desktop.get())->GetDesc(&description);
            rectangle_t rectangle = visible ? get_rectangle(left, top, rotation, description.Width, description.Height) : rectangle_t{};
            HRESULT result = prepare_view(desktop, target);

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            if(!is_empty(rectangle))
            {
                result = create_pipeline();

                if(FAILED(result))
                {
                    return static_cast<int32_t>(result);
                }
            }

            auto source = static_cast<ID3D11Texture2D *>(desktop.get());
            auto destination = static_cast<ID3D11Texture2D *>(target.get());

            if(desktop_changed || resource_changed)
            {
                context->CopyResource(destination, source);
                changed = true;
            }
            else if(!is_empty(previous_rectangle))
            {
                D3D11_BOX box{static_cast<uint32_t>(previous_rectangle.left), static_cast<uint32_t>(previous_rectangle.top), 0u, static_cast<uint32_t>(previous_rectangle.right), static_cast<uint32_t>(previous_rectangle.bottom), 1u};
                context->CopySubresourceRegion(destination, 0u, box.left, box.top, 0u, source, 0u, &box);
                changed = true;
            }

            if(!is_empty(rectangle))
            {
                parameter_t parameter{left, top, shape.type, rotation, description.Width, description.Height, 0u, 0u};
                deferred_context->UpdateSubresource(parameter_buffer.Get(), 0u, nullptr, &parameter, 0u, 0u);
                D3D11_VIEWPORT viewport{static_cast<float>(rectangle.left), static_cast<float>(rectangle.top), static_cast<float>(rectangle.right - rectangle.left), static_cast<float>(rectangle.bottom - rectangle.top), 0.0f, 1.0f};
                deferred_context->RSSetViewports(1u, &viewport);
                ID3D11RenderTargetView *target_list[] = {target_view.Get()};
                ID3D11ShaderResourceView *view_list[] = {desktop_view.Get(), shape_view.Get()};
                ID3D11Buffer *buffer_list[] = {parameter_buffer.Get()};
                deferred_context->OMSetRenderTargets(1u, target_list, nullptr);
                deferred_context->VSSetShader(vertex_shader.Get(), nullptr, 0u);
                deferred_context->PSSetShader(pixel_shader.Get(), nullptr, 0u);
                deferred_context->PSSetShaderResources(0u, 2u, view_list);
                deferred_context->PSSetConstantBuffers(0u, 1u, buffer_list);
                deferred_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                deferred_context->Draw(3u, 0u);
                ComPtr<ID3D11CommandList> command_list;
                result = deferred_context->FinishCommandList(FALSE, (&command_list));

                if(FAILED(result))
                {
                    return static_cast<int32_t>(result);
                }

                // Preserve the renderer's immediate-context state, including D2D bindings.
                context->ExecuteCommandList(command_list.Get(), TRUE);
                changed = true;
            }

            previous_rectangle = rectangle;
            previous_left = left;
            previous_top = top;
            previous_rotation = rotation;
            was_visible = visible;
            shape_changed = false;
            return static_cast<int32_t>(S_OK);
        }
};

screen_pointer::screen_pointer(const shared_ptr<void> &device) : state(make_unique<implementation>(device))
{
}

screen_pointer::~screen_pointer() = default;

int32_t screen_pointer::update_shape(const screen_pointer_shape_t &shape, const vector<uint8_t> &data)
{
    return state->update_shape(shape, data);
}

int32_t screen_pointer::compose_texture(const shared_ptr<void> &desktop, const shared_ptr<void> &target, int32_t left, int32_t top, uint32_t rotation, bool visible, bool desktop_changed, bool &changed)
{
    return state->compose_texture(desktop, target, left, top, rotation, visible, desktop_changed, changed);
}