#include "graphics_renderer.h"
#include "graphics_error.h"
#include "screen_capture.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "common/value.h"
#include "render/command/drawing_command.h"
#include "render/command/draw_line_command.h"
#include "render/command/draw_text_command.h"
#include "render/command/fill_rectangle_command.h"
#include "render/command/outline_rectangle_command.h"
#include "render/command/push_clip_command.h"
#include "render/command/fill_ellipse_command.h"
#include "render/command/outline_ellipse_command.h"
#include "render/command/fill_rounded_rectangle_command.h"
#include "render/command/outline_rounded_rectangle_command.h"
#include "render/command/draw_image_command.h"
#include "render/command/draw_screen_command.h"
#include "render/command/fill_path_command.h"
#include "render/command/outline_path_command.h"
#include "render/drawing_context.h"
#include <d3d11.h>
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <tuple>
#include <memory>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace std;
using Microsoft::WRL::ComPtr;

#define CHECK_HRESULT(result, operation) check_hresult_condition((result), #result, (operation))

class graphics_renderer::implementation
{
    private:
        friend class graphics_recovery_probe;

        class font_hash
        {
            private:
                static constexpr int32_t FIELD_ROTATION = 1;

            public:
                size_t operator()(const font_t &face) const noexcept
                {
                    size_t result = hash<u32string>{}(face.family);
                    result = rotl(result, FIELD_ROTATION) ^ hash<uint64_t>{}(face.size);
                    result = rotl(result, FIELD_ROTATION) ^ hash<bool>{}(face.bold);
                    return rotl(result, FIELD_ROTATION) ^ hash<bool>{}(face.italic);
                }
        };

        struct render_target_t
        {
            shared_ptr<void> texture;
            ComPtr<ID2D1Bitmap1> bitmap;
        };

        struct screen_bitmap_t
        {
            shared_ptr<void> texture;
            ComPtr<ID2D1Bitmap1> bitmap;
        };

        class node_renderer;
        static constexpr uint32_t RED_CHANNEL_SHIFT = 24u;
        static constexpr uint32_t GREEN_CHANNEL_SHIFT = 16u;
        static constexpr uint32_t BLUE_CHANNEL_SHIFT = 8u;
        static constexpr uint32_t COLOR_CHANNEL_MASK = 255u;
        static constexpr float COLOR_CHANNEL_MAXIMUM = 255.0f;
        static constexpr size_t TEXTURE_PIXEL_BYTE_COUNT = 4u;
        static constexpr size_t RED_PIXEL_OFFSET = 0u;
        static constexpr size_t GREEN_PIXEL_OFFSET = 1u;
        static constexpr size_t BLUE_PIXEL_OFFSET = 2u;
        static constexpr size_t ALPHA_PIXEL_OFFSET = 3u;
        static constexpr uint32_t PREMULTIPLY_ROUNDING = COLOR_CHANNEL_MASK / 2u;
        static constexpr size_t FIRST_X_INDEX = 0u;
        static constexpr size_t FIRST_Y_INDEX = 1u;
        static constexpr size_t SECOND_X_INDEX = 2u;
        static constexpr size_t SECOND_Y_INDEX = 3u;
        static constexpr size_t THIRD_X_INDEX = 4u;
        static constexpr size_t THIRD_Y_INDEX = 5u;
        static constexpr size_t MAXIMUM_TEXTURE_API_VALUE = numeric_limits<uint32_t>::max();
        static constexpr uint32_t TEXTURE_MIP_LEVEL_COUNT = 1u;
        static constexpr uint32_t TEXTURE_ARRAY_SIZE = 1u;
        static constexpr uint32_t TEXTURE_SAMPLE_COUNT = 1u;
        static constexpr int32_t FIRST_ADAPTER_INDEX = 0;
        static constexpr double MINIMUM_TEXT_LAYOUT_EXTENT = 1.0;
        static constexpr wchar_t DEFAULT_TEXT_LOCALE[] = L"";
        static constexpr char CREATE_DXGI_FACTORY_OPERATION[] = "CreateDXGIFactory1";
        static constexpr char SELECT_STEAMVR_GPU_OPERATION[] = "IDXGIFactory1::EnumAdapters1";
        static constexpr char CREATE_D3D_DEVICE_OPERATION[] = "D3D11CreateDevice";
        static constexpr char CREATE_D2D_FACTORY_OPERATION[] = "D2D1CreateFactory";
        static constexpr char QUERY_DXGI_DEVICE_OPERATION[] = "ID3D11Device::QueryInterface(IDXGIDevice)";
        static constexpr char CREATE_D2D_DEVICE_OPERATION[] = "ID2D1Factory1::CreateDevice";
        static constexpr char CREATE_D2D_CONTEXT_OPERATION[] = "ID2D1Device::CreateDeviceContext";
        static constexpr char CREATE_TEXT_BRUSH_OPERATION[] = "ID2D1DeviceContext::CreateSolidColorBrush";
        static constexpr char CREATE_DWRITE_FACTORY_OPERATION[] = "DWriteCreateFactory";
        static constexpr char CREATE_TEXT_FORMAT_OPERATION[] = "IDWriteFactory::CreateTextFormat";
        static constexpr char ALLOCATE_WINDOW_TEXTURE_OPERATION[] = "ID3D11Device::CreateTexture2D(window)";
        static constexpr char QUERY_WINDOW_SURFACE_OPERATION[] = "ID3D11Texture2D::QueryInterface(IDXGISurface)";
        static constexpr char CREATE_WINDOW_TARGET_OPERATION[] = "ID2D1DeviceContext::CreateBitmapFromDxgiSurface";
        static constexpr char DRAW_WINDOW_OPERATION[] = "ID2D1DeviceContext::EndDraw";
        static constexpr char LAYOUT_TEXT_OPERATION[] = "IDWriteFactory::CreateTextLayout(render)";
        static constexpr char CREATE_TEXTURE_OPERATION[] = "ID3D11Device::CreateTexture2D(overlay)";
        static constexpr char CREATE_READBACK_TEXTURE_OPERATION[] = "ID3D11Device::CreateTexture2D(readback)";
        static constexpr char READ_WINDOW_TEXTURE_OPERATION[] = "ID3D11DeviceContext::Map";
        static constexpr char CREATE_IMAGE_BITMAP_OPERATION[] = "ID2D1DeviceContext::CreateBitmap(image)";
        static constexpr char CREATE_PATH_GEOMETRY_OPERATION[] = "ID2D1Factory::CreatePathGeometry";
        static constexpr char OPEN_PATH_GEOMETRY_OPERATION[] = "ID2D1PathGeometry::Open";
        static constexpr char CLOSE_PATH_GEOMETRY_OPERATION[] = "ID2D1GeometrySink::Close";
        static constexpr chrono::milliseconds INITIAL_RECOVERY_DELAY{250};
        static constexpr chrono::milliseconds MAXIMUM_RECOVERY_DELAY{4000};
        static constexpr char CHECK_DEVICE_OPERATION[] = "ID3D11Device::GetDeviceRemovedReason";
        static constexpr size_t MAXIMUM_FORMAT_COUNT = 128u;
        static constexpr size_t MAXIMUM_LAYOUT_GENERATION_COUNT = 2048u;
        static constexpr size_t MAXIMUM_CACHED_TEXT_LENGTH = 4096u;
        using layout_key_t = tuple<u32string, u32string, uint64_t, bool, bool, float, float, bool>;
        int32_t adapter;
        device_mode_t mode;
        bool recovery_pending = false;
        chrono::steady_clock::time_point next_recovery{};
        chrono::milliseconds recovery_delay = INITIAL_RECOVERY_DELAY;
        uint64_t device_generation = 1u;
        uint64_t surface_generation = 0u;
        function<HRESULT(HRESULT, string_view)> filter_result;
        ComPtr<ID3D11Device> gpu;
        ComPtr<ID3D11DeviceContext> gpu_context;
        ComPtr<ID2D1Factory1> factory;
        ComPtr<ID2D1Device> drawing_device;
        ComPtr<ID2D1DeviceContext> drawing;
        ComPtr<ID2D1SolidColorBrush> brush;
        ComPtr<IDWriteFactory3> writing;
        unordered_map<font_t, ComPtr<IDWriteTextFormat>, font_hash> format_cache;
        array<map<layout_key_t, ComPtr<IDWriteTextLayout>, less<>>, 2u> layout_cache;
        unordered_map<uint64_t, gpu_surface_t> surface_map;
        unordered_map<uint64_t, ComPtr<ID2D1Bitmap1>> target_map;
        unordered_map<uint64_t, render_target_t> staging_target_map;
        size_t allocated = 0u;
        unordered_map<uint64_t, unordered_map<uint64_t, unique_ptr<node_renderer>>> window_node_cache;
        screen_capture *capture = nullptr;
        unordered_map<uint64_t, screen_surface_t> frame_screen_map;
        unordered_map<uint64_t, unordered_map<uint64_t, screen_surface_t>> window_screen_map;
        unordered_map<uint64_t, vector<uint64_t>> window_screen_id_map;
        unordered_map<uint64_t, uint64_t> window_source_revision_map;
        unordered_map<uint64_t, screen_bitmap_t> screen_bitmap_map;
        vector<screen_state_t> screen_state_list;

        const screen_surface_t &get_screen_surface(uint64_t screen_id)
        {
            auto found = frame_screen_map.find(screen_id);

            if(found == frame_screen_map.end())
            {
                found = frame_screen_map.emplace(screen_id, capture->capture_screen(screen_id)).first;
            }

            return found->second;
        }

        void discard_unused_screen_list(const vector<uint64_t> &screen_id_list)
        {
            for(uint64_t id : screen_id_list)
            {
                bool used = any_of(window_screen_id_map.begin(), window_screen_id_map.end(), [id](const auto &window)
                {
                    return find(window.second.begin(), window.second.end(), id) != window.second.end();
                });

                if(!used)
                {
                    screen_bitmap_map.erase(id);
                    frame_screen_map.erase(id);

                    if(capture != nullptr)
                    {
                        capture->release_screen(id);
                    }
                }
            }
        }

        bool update_window_screen_state(const window_surface_t &item)
        {
            bool source_changed = !window_source_revision_map.contains(item.id) || (window_source_revision_map.at(item.id) != item.revision);

            if(source_changed)
            {
                unordered_set<uint64_t> screen_id_set;

                for(const auto &[node_id, command_list] : item.node_map)
                {
                    for(const auto &command : *command_list)
                    {
                        auto screen_command = dynamic_cast<const draw_screen_command *>(command.get());

                        if(screen_command != nullptr)
                        {
                            screen_id_set.insert(screen_command->SCREEN_ID);
                        }
                    }
                }

                auto &id_list = window_screen_id_map[item.id];
                vector<uint64_t> previous(screen_id_set.begin(), screen_id_set.end());
                id_list.swap(previous);
                discard_unused_screen_list(previous);
                window_source_revision_map[item.id] = item.revision;
            }

            unordered_map<uint64_t, screen_surface_t> current;

            for(uint64_t screen_id : window_screen_id_map[item.id])
            {
                current.emplace(screen_id, get_screen_surface(screen_id));
            }

            auto &previous = window_screen_map[item.id];
            bool changed = current.size() != previous.size();

            for(const auto &[screen_id, surface] : current)
            {
                auto found = previous.find(screen_id);

                if((((found == previous.end()) || (found->second.revision != surface.revision)) || (found->second.texture.get() != surface.texture.get())) || (found->second.available != surface.available))
                {
                    changed = true;
                }

                if((source_changed || (found == previous.end())) || (found->second.available != surface.available))
                {
                    screen_state_list.push_back(screen_state_t{item.id, screen_id, surface.available, surface.error_code});
                }
            }

            return changed;
        }

        void commit_window_screen_state(uint64_t window)
        {
            unordered_map<uint64_t, screen_surface_t> current;

            for(uint64_t screen_id : window_screen_id_map.at(window))
            {
                current.emplace(screen_id, get_screen_surface(screen_id));
            }

            window_screen_map.insert_or_assign(window, move(current));
        }

        void check_hresult_condition(HRESULT result, string_view expression, const char *operation, const source_location &location = source_location::current())
        {
            if(filter_result)
            {
                result = filter_result(result, operation);
            }

            if(FAILED(result))
            {
                graphics_error error(static_cast<int32_t>(result), expression, operation, location);

                if(error.requires_recovery() && !recovery_pending)
                {
                    recovery_pending = true;
                    next_recovery = chrono::steady_clock::now() + recovery_delay;
                }

                throw error;
            }
        }

        static float convert_to_d2d_scalar(double value)
        {
            REQUIRE(isfinite(value) && (abs(value) <= static_cast<double>(numeric_limits<float>::max())), error_key_t::drawing_coordinate_range);
            return static_cast<float>(value);
        }

        static D2D1_RECT_F convert_to_d2d_rectangle(const drawing_rectangle_t &rectangle)
        {
            return D2D1::RectF(convert_to_d2d_scalar(rectangle.left), convert_to_d2d_scalar(rectangle.top), convert_to_d2d_scalar(rectangle.left + rectangle.width), convert_to_d2d_scalar(rectangle.top + rectangle.height));
        }

        static D2D1_ELLIPSE convert_to_d2d_ellipse(const drawing_ellipse_t &ellipse)
        {
            return D2D1::Ellipse(D2D1::Point2F(convert_to_d2d_scalar(ellipse.center_x), convert_to_d2d_scalar(ellipse.center_y)), convert_to_d2d_scalar(ellipse.radius_x), convert_to_d2d_scalar(ellipse.radius_y));
        }

        static D2D1_POINT_2F convert_to_d2d_point(const drawing_path_t::segment_t &segment, size_t x_index, size_t y_index)
        {
            return D2D1::Point2F(convert_to_d2d_scalar(segment.value_list[x_index]), convert_to_d2d_scalar(segment.value_list[y_index]));
        }

        static uint8_t premultiply_channel(uint8_t channel, uint8_t alpha)
        {
            return static_cast<uint8_t>(((static_cast<uint32_t>(channel) * static_cast<uint32_t>(alpha)) + PREMULTIPLY_ROUNDING) / COLOR_CHANNEL_MASK);
        }

        static D2D1_COLOR_F convert_to_d2d_color(uint32_t color)
        {
            return D2D1::ColorF(static_cast<float>((color >> RED_CHANNEL_SHIFT) & COLOR_CHANNEL_MASK) / COLOR_CHANNEL_MAXIMUM, static_cast<float>((color >> GREEN_CHANNEL_SHIFT) & COLOR_CHANNEL_MASK) / COLOR_CHANNEL_MAXIMUM, static_cast<float>((color >> BLUE_CHANNEL_SHIFT) & COLOR_CHANNEL_MASK) / COLOR_CHANNEL_MAXIMUM, static_cast<float>(color & COLOR_CHANNEL_MASK) / COLOR_CHANNEL_MAXIMUM);
        }

        static UINT32 get_text_size(const wstring &value)
        {
            REQUIRE(value.size() <= static_cast<size_t>(numeric_limits<UINT32>::max()), error_key_t::directwrite_text_range);
            return static_cast<UINT32>(value.size());
        }

        static uint32_t get_texture_row_pitch(uint64_t width, uint64_t height)
        {
            REQUIRE((width > 0u) && (height > 0u), error_key_t::invalid_texture_size);
            REQUIRE((width <= static_cast<uint64_t>(MAXIMUM_TEXTURE_API_VALUE)) && (height <= static_cast<uint64_t>(MAXIMUM_TEXTURE_API_VALUE)), error_key_t::texture_address_range);
            REQUIRE(width <= (static_cast<uint64_t>(MAXIMUM_TEXTURE_API_VALUE) / static_cast<uint64_t>(TEXTURE_PIXEL_BYTE_COUNT)), error_key_t::texture_address_range);
            return static_cast<uint32_t>(width * static_cast<uint64_t>(TEXTURE_PIXEL_BYTE_COUNT));
        }

        static size_t get_texture_byte_count(size_t width, size_t height)
        {
            if((width == 0u) || (height == 0u))
            {
                return 0u;
            }

            size_t row = static_cast<size_t>(get_texture_row_pitch(static_cast<uint64_t>(width), static_cast<uint64_t>(height)));
            REQUIRE(height <= (numeric_limits<size_t>::max() / row), error_key_t::texture_address_range);
            return row * height;
        }

        static shared_ptr<void> share_texture(ComPtr<ID3D11Texture2D> texture)
        {
            return shared_ptr<void>(texture.Detach(), [](void *native)
            {
                static_cast<ID3D11Texture2D *>(native)->Release();
            });
        }

        static D3D11_TEXTURE2D_DESC get_texture_description(const shared_ptr<void> &texture)
        {
            D3D11_TEXTURE2D_DESC description{};

            if(texture)
            {
                static_cast<ID3D11Texture2D *>(texture.get())->GetDesc(&description);
            }

            return description;
        }

        static bool is_texture_size(const shared_ptr<void> &texture, size_t width, size_t height)
        {
            auto description = get_texture_description(texture);
            return texture && ((static_cast<size_t>(description.Width) == width) && (static_cast<size_t>(description.Height) == height));
        }

        static size_t get_texture_byte_count(const shared_ptr<void> &texture)
        {
            auto description = get_texture_description(texture);
            return get_texture_byte_count(static_cast<size_t>(description.Width), static_cast<size_t>(description.Height));
        }

        ComPtr<IDWriteTextFormat> get_text_format(const font_t &face)
        {
            auto found = format_cache.find(face);

            if(found != format_cache.end())
            {
                return found->second;
            }

            wstring family = convert_u32str_to_wstr(face.family);
            ComPtr<IDWriteTextFormat> result;
            CHECK_HRESULT(writing->CreateTextFormat(family.c_str(), nullptr, face.bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, face.italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, static_cast<float>(face.size), DEFAULT_TEXT_LOCALE, (&result)), CREATE_TEXT_FORMAT_OPERATION);
            result->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

            if(format_cache.size() >= MAXIMUM_FORMAT_COUNT)
            {
                format_cache.clear();
            }

            format_cache.emplace(face, result);
            return result;
        }

        render_target_t create_target(size_t width, size_t height)
        {
            get_texture_byte_count(width, height);
            render_target_t replacement;
            ComPtr<ID3D11Texture2D> native_texture;
            ComPtr<ID2D1Bitmap1> target;
            D3D11_TEXTURE2D_DESC description{};
            description.Width = static_cast<uint32_t>(width);
            description.Height = static_cast<uint32_t>(height);
            description.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
            description.ArraySize = TEXTURE_ARRAY_SIZE;
            description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            description.SampleDesc.Count = TEXTURE_SAMPLE_COUNT;
            description.Usage = D3D11_USAGE_DEFAULT;
            description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            CHECK_HRESULT(gpu->CreateTexture2D(&description, nullptr, (&native_texture)), ALLOCATE_WINDOW_TEXTURE_OPERATION);
            ComPtr<IDXGISurface> dxgi;
            CHECK_HRESULT(native_texture.As(&dxgi), QUERY_WINDOW_SURFACE_OPERATION);
            D2D1_BITMAP_PROPERTIES1 bitmap_property = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(description.Format, D2D1_ALPHA_MODE_PREMULTIPLIED));
            CHECK_HRESULT(drawing->CreateBitmapFromDxgiSurface(dxgi.Get(), &bitmap_property, (&target)), CREATE_WINDOW_TARGET_OPERATION);
            replacement.texture = share_texture(move(native_texture));
            replacement.bitmap = move(target);
            return replacement;
        }

        void fill_rectangle(const fill_rectangle_command &command)
        {
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->FillRectangle(convert_to_d2d_rectangle(command.RECTANGLE), brush.Get());
        }

        void outline_rectangle(const outline_rectangle_command &command)
        {
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->DrawRectangle(convert_to_d2d_rectangle(command.RECTANGLE), brush.Get(), convert_to_d2d_scalar(command.THICKNESS));
        }

        void draw_line(const draw_line_command &command)
        {
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->DrawLine(D2D1::Point2F(convert_to_d2d_scalar(command.X1), convert_to_d2d_scalar(command.Y1)), D2D1::Point2F(convert_to_d2d_scalar(command.X2), convert_to_d2d_scalar(command.Y2)), brush.Get(), convert_to_d2d_scalar(command.THICKNESS));
        }

        void push_clip(const push_clip_command &command)
        {
            drawing->PushAxisAlignedClip(convert_to_d2d_rectangle(command.RECTANGLE), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        }

        void pop_clip()
        {
            drawing->PopAxisAlignedClip();
        }

        ComPtr<IDWriteTextLayout> create_text_layout(const draw_text_command &command)
        {
            auto format = get_text_format(command.FONT);
            format->SetTextAlignment(command.CENTER ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
            format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            auto text = convert_u32str_to_wstr(command.TEXT);
            ComPtr<IDWriteTextLayout> layout;
            CHECK_HRESULT(writing->CreateTextLayout(text.c_str(), get_text_size(text), format.Get(), convert_to_d2d_scalar(max(MINIMUM_TEXT_LAYOUT_EXTENT, command.RECTANGLE.width)), convert_to_d2d_scalar(max(MINIMUM_TEXT_LAYOUT_EXTENT, command.RECTANGLE.height)), layout.GetAddressOf()), LAYOUT_TEXT_OPERATION);
            return layout;
        }

        ComPtr<IDWriteTextLayout> get_text_layout(const draw_text_command &command)
        {
            const auto &face = command.FONT;

            if((command.TEXT.size() > MAXIMUM_CACHED_TEXT_LENGTH) || (face.family.size() > MAXIMUM_CACHED_TEXT_LENGTH))
            {
                return create_text_layout(command);
            }

            float width = convert_to_d2d_scalar(max(MINIMUM_TEXT_LAYOUT_EXTENT, command.RECTANGLE.width));
            float height = convert_to_d2d_scalar(max(MINIMUM_TEXT_LAYOUT_EXTENT, command.RECTANGLE.height));
            auto key = make_tuple(u32string_view(command.TEXT), u32string_view(face.family), face.size, face.bold, face.italic, width, height, command.CENTER);
            auto &current = layout_cache.front();
            auto &previous = layout_cache.back();

            if(auto found = current.find(key); found != current.end())
            {
                return found->second;
            }

            if(auto found = previous.find(key); found != previous.end())
            {
                auto entry = previous.extract(found);

                if(current.size() >= MAXIMUM_LAYOUT_GENERATION_COUNT)
                {
                    current.swap(previous);
                    current.clear();
                }

                return current.insert(move(entry)).position->second;
            }

            auto layout = create_text_layout(command);

            if(current.size() >= MAXIMUM_LAYOUT_GENERATION_COUNT)
            {
                current.swap(previous);
                current.clear();
            }

            current.emplace(layout_key_t{command.TEXT, face.family, face.size, face.bold, face.italic, width, height, command.CENTER}, layout);
            return layout;
        }

        void draw_text(const draw_text_command &command, IDWriteTextLayout *layout)
        {
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->PushAxisAlignedClip(convert_to_d2d_rectangle(command.RECTANGLE), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            drawing->DrawTextLayout(D2D1::Point2F(convert_to_d2d_scalar(command.RECTANGLE.left), convert_to_d2d_scalar(command.RECTANGLE.top)), layout, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
            drawing->PopAxisAlignedClip();
        }

        void fill_ellipse(const fill_ellipse_command &command)
        {
            auto ellipse = convert_to_d2d_ellipse(command.ELLIPSE);
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->FillEllipse(&ellipse, brush.Get());
        }

        void outline_ellipse(const outline_ellipse_command &command)
        {
            auto ellipse = convert_to_d2d_ellipse(command.ELLIPSE);
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->DrawEllipse(&ellipse, brush.Get(), convert_to_d2d_scalar(command.THICKNESS));
        }

        void fill_rounded_rectangle(const fill_rounded_rectangle_command &command)
        {
            D2D1_ROUNDED_RECT rectangle{convert_to_d2d_rectangle(command.RECTANGLE), convert_to_d2d_scalar(command.RADIUS_X), convert_to_d2d_scalar(command.RADIUS_Y)};
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->FillRoundedRectangle(&rectangle, brush.Get());
        }

        void outline_rounded_rectangle(const outline_rounded_rectangle_command &command)
        {
            D2D1_ROUNDED_RECT rectangle{convert_to_d2d_rectangle(command.RECTANGLE), convert_to_d2d_scalar(command.RADIUS_X), convert_to_d2d_scalar(command.RADIUS_Y)};
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->DrawRoundedRectangle(&rectangle, brush.Get(), convert_to_d2d_scalar(command.THICKNESS));
        }

        ComPtr<ID2D1Bitmap1> create_image_bitmap(const draw_image_command &command)
        {
            uint32_t row_pitch = get_texture_row_pitch(command.IMAGE_WIDTH, command.IMAGE_HEIGHT);
            size_t width = static_cast<size_t>(command.IMAGE_WIDTH);
            size_t height = static_cast<size_t>(command.IMAGE_HEIGHT);
            REQUIRE(command.PIXEL_DATA.size() == get_texture_byte_count(width, height), error_key_t::invalid_texture_pixel_count);
            vector<uint8_t> pixel_data(command.PIXEL_DATA.size());

            for(size_t index = 0u;index < pixel_data.size();index += TEXTURE_PIXEL_BYTE_COUNT)
            {
                uint8_t alpha = command.PIXEL_DATA[index + ALPHA_PIXEL_OFFSET];
                pixel_data[index + RED_PIXEL_OFFSET] = premultiply_channel(command.PIXEL_DATA[index + BLUE_PIXEL_OFFSET], alpha);
                pixel_data[index + GREEN_PIXEL_OFFSET] = premultiply_channel(command.PIXEL_DATA[index + GREEN_PIXEL_OFFSET], alpha);
                pixel_data[index + BLUE_PIXEL_OFFSET] = premultiply_channel(command.PIXEL_DATA[index + RED_PIXEL_OFFSET], alpha);
                pixel_data[index + ALPHA_PIXEL_OFFSET] = alpha;
            }

            auto bitmap_property = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            ComPtr<ID2D1Bitmap1> bitmap;
            CHECK_HRESULT(drawing->CreateBitmap(D2D1::SizeU(static_cast<uint32_t>(width), static_cast<uint32_t>(height)), pixel_data.data(), row_pitch, &bitmap_property, bitmap.GetAddressOf()), CREATE_IMAGE_BITMAP_OPERATION);
            return bitmap;
        }

        void draw_image(const draw_image_command &command, ID2D1Bitmap1 *bitmap)
        {
            auto rectangle = convert_to_d2d_rectangle(command.RECTANGLE);
            drawing->DrawBitmap(bitmap, &rectangle, convert_to_d2d_scalar(command.OPACITY), D2D1_INTERPOLATION_MODE_LINEAR, nullptr, nullptr);
        }

        void draw_screen(const draw_screen_command &command)
        {
            const auto &surface = get_screen_surface(command.SCREEN_ID);

            if(!surface.available || !surface.texture)
            {
                screen_bitmap_map.erase(command.SCREEN_ID);
                return;
            }

            auto &cached = screen_bitmap_map[command.SCREEN_ID];

            if((cached.texture.get() != surface.texture.get()) || !cached.bitmap)
            {
                ComPtr<IDXGISurface> source;
                auto texture = static_cast<ID3D11Texture2D *>(surface.texture.get());
                CHECK_HRESULT(texture->QueryInterface(IID_PPV_ARGS(&source)), QUERY_WINDOW_SURFACE_OPERATION);
                auto property = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
                ComPtr<ID2D1Bitmap1> bitmap;
                CHECK_HRESULT(drawing->CreateBitmapFromDxgiSurface(source.Get(), &property, (&bitmap)), CREATE_WINDOW_TARGET_OPERATION);
                cached.texture = surface.texture;
                cached.bitmap = move(bitmap);
            }

            auto rectangle = convert_to_d2d_rectangle(command.RECTANGLE);
            drawing->DrawBitmap(cached.bitmap.Get(), &rectangle, 1.0f, D2D1_INTERPOLATION_MODE_LINEAR, nullptr, nullptr);
        }

        ComPtr<ID2D1PathGeometry> create_path_geometry(const drawing_path_t &path)
        {
            ComPtr<ID2D1PathGeometry> geometry;
            CHECK_HRESULT(factory->CreatePathGeometry(geometry.GetAddressOf()), CREATE_PATH_GEOMETRY_OPERATION);
            ComPtr<ID2D1GeometrySink> sink;
            CHECK_HRESULT(geometry->Open(sink.GetAddressOf()), OPEN_PATH_GEOMETRY_OPERATION);
            sink->SetFillMode((path.fill_rule == drawing_path_t::fill_rule_t::non_zero) ? D2D1_FILL_MODE_WINDING : D2D1_FILL_MODE_ALTERNATE);
            bool figure_open = false;

            for(const auto &segment : path.segment_list)
            {
                switch(segment.operation)
                {
                    case drawing_path_t::operation_t::move:
                    {
                        if(figure_open)
                        {
                            sink->EndFigure(D2D1_FIGURE_END_OPEN);
                        }

                        sink->BeginFigure(convert_to_d2d_point(segment, FIRST_X_INDEX, FIRST_Y_INDEX), D2D1_FIGURE_BEGIN_FILLED);
                        figure_open = true;
                        break;
                    }

                    case drawing_path_t::operation_t::line:
                    {
                        sink->AddLine(convert_to_d2d_point(segment, FIRST_X_INDEX, FIRST_Y_INDEX));
                        break;
                    }

                    case drawing_path_t::operation_t::quadratic:
                    {
                        D2D1_QUADRATIC_BEZIER_SEGMENT curve{convert_to_d2d_point(segment, FIRST_X_INDEX, FIRST_Y_INDEX), convert_to_d2d_point(segment, SECOND_X_INDEX, SECOND_Y_INDEX)};
                        sink->AddQuadraticBezier(&curve);
                        break;
                    }

                    case drawing_path_t::operation_t::cubic:
                    {
                        D2D1_BEZIER_SEGMENT curve{convert_to_d2d_point(segment, FIRST_X_INDEX, FIRST_Y_INDEX), convert_to_d2d_point(segment, SECOND_X_INDEX, SECOND_Y_INDEX), convert_to_d2d_point(segment, THIRD_X_INDEX, THIRD_Y_INDEX)};
                        sink->AddBezier(&curve);
                        break;
                    }

                    case drawing_path_t::operation_t::arc:
                    {
                        auto point = convert_to_d2d_point(segment, FIRST_X_INDEX, FIRST_Y_INDEX);

                        if((segment.value_list[SECOND_X_INDEX] == 0.0) || (segment.value_list[SECOND_Y_INDEX] == 0.0))
                        {
                            sink->AddLine(point);
                        }
                        else
                        {
                            D2D1_ARC_SEGMENT arc{point, D2D1::SizeF(convert_to_d2d_scalar(segment.value_list[SECOND_X_INDEX]), convert_to_d2d_scalar(segment.value_list[SECOND_Y_INDEX])), convert_to_d2d_scalar(segment.value_list[THIRD_X_INDEX]), segment.clockwise ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, segment.large_arc ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL};
                            sink->AddArc(&arc);
                        }

                        break;
                    }

                    case drawing_path_t::operation_t::close:
                    {
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        figure_open = false;
                        break;
                    }
                }
            }

            if(figure_open)
            {
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
            }

            CHECK_HRESULT(sink->Close(), CLOSE_PATH_GEOMETRY_OPERATION);
            return geometry;
        }

        void fill_path(const fill_path_command &command, ID2D1PathGeometry *geometry)
        {
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->FillGeometry(geometry, brush.Get());
        }

        void outline_path(const outline_path_command &command, ID2D1PathGeometry *geometry)
        {
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->DrawGeometry(geometry, brush.Get(), convert_to_d2d_scalar(command.THICKNESS));
        }

        class node_renderer final : public drawing_context
        {
            private:
                implementation &renderer;
                shared_ptr<const drawing_command_list> command_list;
                unordered_map<const draw_image_command *, ComPtr<ID2D1Bitmap1>> image_cache;
                unordered_map<const drawing_path_t *, ComPtr<ID2D1PathGeometry>> path_cache;
                size_t clip_depth = 0u;

                void clear_clip_stack()
                {
                    while(clip_depth > 0u)
                    {
                        renderer.pop_clip();
                        clip_depth--;
                    }
                }

                ID2D1PathGeometry *get_path_geometry(const drawing_path_t &path)
                {
                    auto found = path_cache.find(&path);

                    if(found == path_cache.end())
                    {
                        auto geometry = renderer.create_path_geometry(path);
                        found = path_cache.emplace(&path, move(geometry)).first;
                    }

                    return found->second.Get();
                }

            public:
                node_renderer(implementation &renderer, shared_ptr<const drawing_command_list> command_list) : renderer(renderer), command_list(move(command_list))
                {
                }

                const shared_ptr<const drawing_command_list> &get_command_list() const
                {
                    return command_list;
                }

                void fill_rectangle(const fill_rectangle_command &command) override
                {
                    renderer.fill_rectangle(command);
                }

                void outline_rectangle(const outline_rectangle_command &command) override
                {
                    renderer.outline_rectangle(command);
                }

                void draw_line(const draw_line_command &command) override
                {
                    renderer.draw_line(command);
                }

                void draw_text(const draw_text_command &command) override
                {
                    auto layout = renderer.get_text_layout(command);
                    renderer.draw_text(command, layout.Get());
                }

                void push_clip(const push_clip_command &command) override
                {
                    renderer.push_clip(command);
                    clip_depth++;
                }

                void pop_clip() override
                {
                    if(clip_depth == 0u)
                    {
                        return;
                    }

                    renderer.pop_clip();
                    clip_depth--;
                }

                void fill_ellipse(const fill_ellipse_command &command) override
                {
                    renderer.fill_ellipse(command);
                }

                void outline_ellipse(const outline_ellipse_command &command) override
                {
                    renderer.outline_ellipse(command);
                }

                void fill_rounded_rectangle(const fill_rounded_rectangle_command &command) override
                {
                    renderer.fill_rounded_rectangle(command);
                }

                void outline_rounded_rectangle(const outline_rounded_rectangle_command &command) override
                {
                    renderer.outline_rounded_rectangle(command);
                }

                void draw_image(const draw_image_command &command) override
                {
                    auto found = image_cache.find(&command);

                    if(found == image_cache.end())
                    {
                        auto bitmap = renderer.create_image_bitmap(command);
                        found = image_cache.emplace(&command, move(bitmap)).first;
                    }

                    renderer.draw_image(command, found->second.Get());
                }

                void draw_screen(const draw_screen_command &command) override
                {
                    renderer.draw_screen(command);
                }

                void fill_path(const fill_path_command &command) override
                {
                    renderer.fill_path(command, get_path_geometry(command.PATH));
                }

                void outline_path(const outline_path_command &command) override
                {
                    renderer.outline_path(command, get_path_geometry(command.PATH));
                }

                size_t get_image_byte_count() const
                {
                    size_t total = 0u;

                    for(const auto &[command, bitmap] : image_cache)
                    {
                        auto size = bitmap->GetPixelSize();
                        total += renderer.get_texture_byte_count(static_cast<size_t>(size.width), static_cast<size_t>(size.height));
                    }

                    return total;
                }

                void execute_command_list()
                {
                    try
                    {
                        for(const auto &command : *command_list)
                        {
                            command->execute(*this);
                        }
                    }
                    catch(...)
                    {
                        clear_clip_stack();
                        throw;
                    }

                    clear_clip_stack();
                }
        };

        void draw(const window_surface_t &surface)
        {
            auto &node_cache = window_node_cache[surface.id];

            erase_if(node_cache, [&](const auto &entry)
            {
                return !surface.node_map.contains(entry.first);
            });

            for(auto id : surface.order)
            {
                const auto &command_list = surface.node_map.at(id);
                auto &node = node_cache[id];

                if(!node || (node->get_command_list() != command_list))
                {
                    node = make_unique<node_renderer>(*this, command_list);
                }

                node->execute_command_list();
            }
        }

        void release_device()
        {
            if(drawing)
            {
                drawing->SetTarget(nullptr);
            }

            window_node_cache.clear();
            frame_screen_map.clear();
            window_screen_map.clear();
            window_screen_id_map.clear();
            window_source_revision_map.clear();
            screen_bitmap_map.clear();
            screen_state_list.clear();
            layout_cache = {};
            format_cache.clear();
            surface_map.clear();
            target_map.clear();
            staging_target_map.clear();
            allocated = 0u;
            brush.Reset();
            drawing.Reset();
            drawing_device.Reset();
            factory.Reset();
            writing.Reset();

            if(gpu_context)
            {
                gpu_context->ClearState();
                gpu_context->Flush();
            }

            gpu_context.Reset();
            gpu.Reset();
        }

        void create_device()
        {
            ComPtr<IDXGIAdapter1> selected;

            if((mode == device_mode_t::hardware) && (adapter >= FIRST_ADAPTER_INDEX))
            {
                ComPtr<IDXGIFactory1> adapter_factory;
                CHECK_HRESULT(CreateDXGIFactory1(IID_PPV_ARGS(&adapter_factory)), CREATE_DXGI_FACTORY_OPERATION);
                CHECK_HRESULT(adapter_factory->EnumAdapters1(static_cast<uint32_t>(adapter), (&selected)), SELECT_STEAMVR_GPU_OPERATION);
            }

            D3D_FEATURE_LEVEL level{};
            D3D_DRIVER_TYPE driver_type = (mode == device_mode_t::software) ? D3D_DRIVER_TYPE_WARP : (selected ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE);
            CHECK_HRESULT(D3D11CreateDevice(selected.Get(), driver_type, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0u, D3D11_SDK_VERSION, (&gpu), &level, (&gpu_context)), CREATE_D3D_DEVICE_OPERATION);
            D2D1_FACTORY_OPTIONS factory_option{};
            CHECK_HRESULT(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory_option, factory.GetAddressOf()), CREATE_D2D_FACTORY_OPERATION);
            ComPtr<IDXGIDevice> dxgi;
            CHECK_HRESULT(gpu.As(&dxgi), QUERY_DXGI_DEVICE_OPERATION);
            CHECK_HRESULT(factory->CreateDevice(dxgi.Get(), (&drawing_device)), CREATE_D2D_DEVICE_OPERATION);
            CHECK_HRESULT(drawing_device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, (&drawing)), CREATE_D2D_CONTEXT_OPERATION);
            CHECK_HRESULT(drawing->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), (&brush)), CREATE_TEXT_BRUSH_OPERATION);
            CHECK_HRESULT(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory3), reinterpret_cast<IUnknown **>(writing.GetAddressOf())), CREATE_DWRITE_FACTORY_OPERATION);
            drawing->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        }

    public:
        explicit implementation(int32_t adapter, device_mode_t mode = device_mode_t::hardware) : adapter(adapter), mode(mode)
        {
            create_device();
        }

        ~implementation()
        {
            release_device();
        }

        void set_capture(screen_capture *value)
        {
            capture = value;
        }

        bool is_recovery_pending() const
        {
            return recovery_pending;
        }

        void check_device()
        {
            if(recovery_pending)
            {
                throw graphics_error(static_cast<int32_t>(D2DERR_RECREATE_TARGET), "device_ready", CHECK_DEVICE_OPERATION);
            }

            CHECK_HRESULT(gpu->GetDeviceRemovedReason(), CHECK_DEVICE_OPERATION);
        }

        bool prepare_frame()
        {
            frame_screen_map.clear();
            screen_state_list.clear();

            if(!recovery_pending)
            {
                check_device();
                return true;
            }

            auto now = chrono::steady_clock::now();

            if(now < next_recovery)
            {
                return false;
            }

            recovery_delay = min(recovery_delay * int32_t{2}, MAXIMUM_RECOVERY_DELAY);
            release_device();

            try
            {
                create_device();
            }
            catch(...)
            {
                release_device();
                next_recovery = chrono::steady_clock::now() + recovery_delay;
                throw;
            }

            recovery_pending = false;
            recovery_delay = INITIAL_RECOVERY_DELAY;
            device_generation++;
            return true;
        }

        void flush_command_list()
        {
            gpu_context->Flush();
            check_device();
        }

        uint64_t get_device_generation() const
        {
            return device_generation;
        }

        shared_ptr<void> get_capture_device() const
        {
            gpu->AddRef();

            return shared_ptr<void>(gpu.Get(), [](void *device)
            {
                static_cast<ID3D11Device *>(device)->Release();
            });
        }

        gpu_surface_t &get_surface(const window_surface_t &item)
        {
            check_device();
            get_texture_row_pitch(static_cast<uint64_t>(item.width), static_cast<uint64_t>(item.height));
            auto &surface = surface_map[item.id];
            size_t width = static_cast<size_t>(item.width);
            size_t height = static_cast<size_t>(item.height);
            bool changed = !is_texture_size(surface.texture, width, height);
            bool screen_changed = update_window_screen_state(item);

            if((changed || (surface.revision != item.revision)) || screen_changed)
            {
                auto &target = target_map[item.id];
                auto &back = staging_target_map[item.id];

                if(!is_texture_size(back.texture, width, height))
                {
                    auto replacement = create_target(width, height);
                    allocated = (allocated - get_texture_byte_count(back.texture)) + get_texture_byte_count(replacement.texture);
                    back = move(replacement);
                }

                drawing->SetTarget(back.bitmap.Get());
                drawing->BeginDraw();

                try
                {
                    drawing->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
                    draw(item);
                }
                catch(...)
                {
                    HRESULT result = drawing->EndDraw();
                    drawing->SetTarget(nullptr);
                    CHECK_HRESULT(result, DRAW_WINDOW_OPERATION);
                    throw;
                }

                HRESULT result = drawing->EndDraw();
                drawing->SetTarget(nullptr);
                CHECK_HRESULT(result, DRAW_WINDOW_OPERATION);
                gpu_context->Flush();
                check_device();
                swap(surface.texture, back.texture);
                swap(target, back.bitmap);
                surface.revision = item.revision;
                surface_generation++;
                surface.generation = surface_generation;
                commit_window_screen_state(item.id);
            }

            return surface;
        }

        void discard(uint64_t window)
        {
            auto found = surface_map.find(window);

            if(found != surface_map.end())
            {
                allocated -= get_texture_byte_count(found->second.texture);
                surface_map.erase(found);
            }

            auto back = staging_target_map.find(window);

            if(back != staging_target_map.end())
            {
                allocated -= get_texture_byte_count(back->second.texture);
                staging_target_map.erase(back);
            }

            target_map.erase(window);
            window_node_cache.erase(window);
            window_screen_map.erase(window);

            if(auto removed = window_screen_id_map.extract(window); removed)
            {
                discard_unused_screen_list(removed.mapped());
            }

            window_source_revision_map.erase(window);

            if(surface_map.empty())
            {
                layout_cache = {};
                format_cache.clear();
            }
        }

        size_t get_byte_count() const
        {
            size_t total = allocated;

            for(const auto &[window, node_map] : window_node_cache)
            {
                for(const auto &[id, node] : node_map)
                {
                    if(node)
                    {
                        total += node->get_image_byte_count();
                    }
                }
            }

            return total;
        }

        vector<screen_state_t> take_screen_state_list()
        {
            return exchange(screen_state_list, {});
        }

        shared_ptr<void> create_texture(size_t width, size_t height, const vector<uint8_t> &pixel_data)
        {
            check_device();
            REQUIRE((width > 0u) && (height > 0u), error_key_t::invalid_texture_size);
            REQUIRE(pixel_data.size() == get_texture_byte_count(width, height), error_key_t::invalid_texture_pixel_count);
            ComPtr<ID3D11Texture2D> native_texture;
            D3D11_TEXTURE2D_DESC description{};
            description.Width = static_cast<uint32_t>(width);
            description.Height = static_cast<uint32_t>(height);
            description.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
            description.ArraySize = TEXTURE_ARRAY_SIZE;
            description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            description.SampleDesc.Count = TEXTURE_SAMPLE_COUNT;
            description.Usage = D3D11_USAGE_IMMUTABLE;
            description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA data{pixel_data.data(), static_cast<uint32_t>(width * TEXTURE_PIXEL_BYTE_COUNT), 0u};
            CHECK_HRESULT(gpu->CreateTexture2D(&description, &data, (&native_texture)), CREATE_TEXTURE_OPERATION);
            return share_texture(move(native_texture));
        }

        vector<uint8_t> read_back(const gpu_surface_t &surface)
        {
            check_device();
            REQUIRE(static_cast<bool>(surface.texture), error_key_t::invalid_texture_size);
            auto description = get_texture_description(surface.texture);
            auto native_texture = static_cast<ID3D11Texture2D *>(surface.texture.get());
            description.Usage = D3D11_USAGE_STAGING;
            description.BindFlags = 0u;
            description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ComPtr<ID3D11Texture2D> copy;
            CHECK_HRESULT(gpu->CreateTexture2D(&description, nullptr, (&copy)), CREATE_READBACK_TEXTURE_OPERATION);
            gpu_context->CopyResource(copy.Get(), native_texture);
            size_t width = description.Width;
            size_t height = description.Height;
            vector<uint8_t> result(get_texture_byte_count(width, height));
            D3D11_MAPPED_SUBRESOURCE mapped{};
            HRESULT status = gpu_context->Map(copy.Get(), 0u, D3D11_MAP_READ, 0u, &mapped);

            try
            {
                CHECK_HRESULT(status, READ_WINDOW_TEXTURE_OPERATION);
            }
            catch(...)
            {
                if(SUCCEEDED(status))
                {
                    gpu_context->Unmap(copy.Get(), 0u);
                }

                throw;
            }

            size_t row_size = width * TEXTURE_PIXEL_BYTE_COUNT;
            size_t row_pitch = mapped.RowPitch;

            for(size_t y = 0u;y < height;y++)
            {
                auto row = static_cast<const uint8_t *>(mapped.pData) + (y * row_pitch);
                memcpy(result.data() + (y * row_size), row, row_size);
            }

            gpu_context->Unmap(copy.Get(), 0u);
            return result;
        }
};

graphics_renderer::graphics_renderer(int32_t adapter, device_mode_t mode) : state(make_unique<implementation>(adapter, mode)), capture(make_unique<screen_capture>(*this))
{
    state->set_capture(capture.get());
}

graphics_renderer::~graphics_renderer() = default;

shared_ptr<void> graphics_renderer::get_capture_device() const
{
    return state->get_capture_device();
}

bool graphics_renderer::prepare_frame()
{
    if(state->is_recovery_pending())
    {
        state->set_capture(nullptr);
        capture.reset();
    }

    bool ready = state->prepare_frame();

    if(ready && !capture)
    {
        capture = make_unique<screen_capture>(*this);
        state->set_capture(capture.get());
    }

    return ready;
}

void graphics_renderer::check_device()
{
    state->check_device();
}

uint64_t graphics_renderer::get_device_generation() const
{
    return state->get_device_generation();
}

void graphics_renderer::flush_command_list()
{
    state->flush_command_list();
}

gpu_surface_t &graphics_renderer::get_surface(const window_surface_t &item)
{
    return state->get_surface(item);
}

void graphics_renderer::discard(uint64_t window)
{
    state->discard(window);
}

size_t graphics_renderer::get_byte_count() const
{
    return state->get_byte_count();
}

shared_ptr<void> graphics_renderer::create_texture(size_t width, size_t height, const vector<uint8_t> &pixel_data)
{
    return state->create_texture(width, height, pixel_data);
}

vector<uint8_t> graphics_renderer::read_back(const gpu_surface_t &surface)
{
    return state->read_back(surface);
}

vector<screen_state_t> graphics_renderer::take_screen_state_list()
{
    return state->take_screen_state_list();
}

#undef CHECK_HRESULT