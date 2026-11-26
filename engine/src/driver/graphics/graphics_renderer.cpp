#include "graphics_renderer.h"
#include "graphics_error.h"
#include "screen_capture.h"
#include "screen_frame_rate.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "common/value.h"
#include "render/command/drawing_command.h"
#include "render/command/draw_line_command.h"
#include "render/command/draw_text_command.h"
#include "render/command/draw_rich_text_command.h"
#include "render/command/fill_rectangle_command.h"
#include "render/command/outline_rectangle_command.h"
#include "render/command/push_clip_command.h"
#include "render/command/pop_clip_command.h"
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
                    result = rotl(result, FIELD_ROTATION) ^ hash<bool>{}(face.italic);
                    result = rotl(result, FIELD_ROTATION) ^ hash<bool>{}(face.underline);
                    return rotl(result, FIELD_ROTATION) ^ hash<bool>{}(face.strikethrough);
                }
        };

        struct render_target_t
        {
            ComPtr<ID3D11Texture2D> drawing_texture;
            ComPtr<ID2D1Bitmap1> bitmap;
            shared_ptr<void> submission_texture;
            ComPtr<ID3D11ShaderResourceView> mip_view;
            size_t byte_count = 0u;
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
        static constexpr char ALLOCATE_WINDOW_MIP_TEXTURE_OPERATION[] = "ID3D11Device::CreateTexture2D(window mip chain)";
        static constexpr char CREATE_WINDOW_MIP_VIEW_OPERATION[] = "ID3D11Device::CreateShaderResourceView(window mip chain)";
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
        static constexpr size_t MAXIMUM_RICH_LAYOUT_COUNT = 128u;
        static constexpr size_t MAXIMUM_CACHED_RUN_COUNT = 256u;
        using layout_key_t = tuple<u32string, u32string, uint64_t, bool, bool, bool, bool, float, float, bool>;
        using rich_layout_key_t = tuple<u32string, uint64_t, bool, bool, bool, bool, float, float, bool, horizontal_alignment_t, vertical_alignment_t, vector<rich_text_t>>;

        struct rich_layout_t
        {
            ComPtr<IDWriteTextLayout> layout;
            vector<pair<D2D1_RECT_F, uint32_t>> highlight_list;
        };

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
        map<rich_layout_key_t, shared_ptr<const rich_layout_t>, less<>> rich_layout_cache;
        unordered_map<uint64_t, gpu_surface_t> surface_map;
        unordered_map<uint64_t, render_target_t> target_map;
        unordered_map<uint64_t, render_target_t> staging_target_map;
        size_t allocated = 0u;
        unordered_map<uint64_t, unordered_map<uint64_t, unique_ptr<node_renderer>>> window_node_cache;
        screen_capture *capture = nullptr;
        unordered_map<uint64_t, screen_surface_t> frame_screen_map;
        unordered_map<uint64_t, unordered_map<uint64_t, screen_surface_t>> window_screen_map;
        using screen_node_map_type = unordered_map<uint64_t, unordered_set<uint64_t>>;

        struct capture_sample_t
        {
            screen_frame_rate rate;
            uint64_t generation = 0u;
            uint64_t revision = 0u;
        };

        struct window_screen_sample_t
        {
            screen_frame_rate rate;
            screen_state_t current;
            screen_state_t reported;
            bool subscription_changed = true;
        };

        unordered_map<uint64_t, screen_node_map_type> window_screen_node_map;
        unordered_map<uint64_t, capture_sample_t> screen_capture_sample_map;
        unordered_map<uint64_t, unordered_map<uint64_t, window_screen_sample_t>> window_screen_sample_map;
        unordered_map<uint64_t, uint64_t> window_source_revision_map;
        unordered_map<uint64_t, screen_bitmap_t> screen_bitmap_map;
        vector<screen_state_t> screen_state_list;
        chrono::steady_clock::time_point next_screen_report = chrono::steady_clock::now() + screen_frame_rate::REPORT_INTERVAL;
        bool screen_state_changed = false;

        struct pointer_hit_t
        {
            optional<surface_hit_t> hover;
            optional<surface_hit_t> capture;
        };

        struct screen_laser_t
        {
            const draw_screen_command *command;
            screen_cursor_t cursor;

            bool operator==(const screen_laser_t &other) const = default;
        };

        struct cursor_patch_t
        {
            screen_pointer_patch_t patch;
            screen_bitmap_t bitmap;
            shared_ptr<void> desktop;
            screen_cursor_t cursor;
            uint64_t revision = 0u;
            uint32_t rotation = 0u;
        };

        array<pointer_hit_t, 2u> frame_pointer_list;
        unordered_map<uint64_t, screen_laser_t> window_laser_map;
        optional<screen_laser_t> laser_cursor;
        shared_ptr<const screen_pointer_image_t> latest_shape;
        shared_ptr<const screen_pointer_image_t> uploaded_shape;
        unique_ptr<screen_pointer> pointer_compositor;
        cursor_patch_t laser_patch;
        optional<uint64_t> laser_patch_screen;
        unordered_map<uint64_t, cursor_patch_t> screen_patch_map;

        static bool contains_hit(const drawing_rectangle_t &rectangle, const surface_hit_t &hit)
        {
            return ((rectangle.left <= hit.left) && (hit.left < (rectangle.left + rectangle.width))) && ((rectangle.top <= hit.top) && (hit.top < (rectangle.top + rectangle.height)));
        }

        static const draw_screen_command *get_hit_screen(const window_surface_t &window, const surface_hit_t &hit)
        {
            for(auto node = window.order.rbegin();node != window.order.rend();node++)
            {
                const draw_screen_command *target = nullptr;
                size_t depth = 0u;
                size_t rejected_depth = 0u;

                for(const auto &command : *window.node_map.at(*node))
                {
                    if(auto clip = dynamic_cast<const push_clip_command *>(command.get()))
                    {
                        depth++;

                        if((rejected_depth == 0u) && !contains_hit(clip->RECTANGLE, hit))
                        {
                            rejected_depth = depth;
                        }
                    }
                    else if(dynamic_cast<const pop_clip_command *>(command.get()))
                    {
                        if(depth == rejected_depth)
                        {
                            rejected_depth = 0u;
                        }

                        depth--;
                    }
                    else if(auto screen = dynamic_cast<const draw_screen_command *>(command.get()); (screen && (rejected_depth == 0u)) && contains_hit(screen->RECTANGLE, hit))
                    {
                        target = screen;
                    }
                }

                if(target != nullptr)
                {
                    return target;
                }
            }

            return nullptr;
        }

        optional<screen_laser_t> get_laser_cursor(const window_surface_t &window)
        {
            if((!window.enabled || !latest_shape) || window_screen_node_map.at(window.id).empty())
            {
                return {};
            }

            // A capture chooses the screen at the original press. Its current hit can move beyond the image.

            for(bool captured : {true, false})
            {
                for(const auto &pointer : frame_pointer_list)
                {
                    const auto &target = captured ? pointer.capture : pointer.hover;

                    if((!target || (target->window != window.id)) || (!captured && pointer.capture))
                    {
                        continue;
                    }

                    auto command = get_hit_screen(window, *target);

                    if((command == nullptr) || !command->ACCEPT_POINTER)
                    {
                        continue;
                    }

                    const auto &surface = get_screen_surface(command->SCREEN_ID);

                    if(((!surface.available || surface.cursor.embedded) || (surface.width == 0u)) || (surface.height == 0u))
                    {
                        continue;
                    }

                    const auto &hit = pointer.hover ? (*pointer.hover) : (*target);
                    const auto &rect = command->RECTANGLE;
                    double x = clamp((hit.left - rect.left) / rect.width, 0.0, 1.0);
                    double y = clamp((hit.top - rect.top) / rect.height, 0.0, 1.0);
                    int32_t left = static_cast<int32_t>(lround(x * static_cast<double>(surface.width - 1u))) - latest_shape->hotspot_x;
                    int32_t top = static_cast<int32_t>(lround(y * static_cast<double>(surface.height - 1u))) - latest_shape->hotspot_y;
                    return screen_laser_t{command, {left, top, true, latest_shape}};
                }
            }

            return {};
        }

        void record_screen_capture(uint64_t screen_id, const screen_surface_t &surface, chrono::steady_clock::time_point now)
        {
            auto &sample = screen_capture_sample_map[screen_id];
            auto captured = (surface.capture_time == chrono::steady_clock::time_point{}) ? now : min(surface.capture_time, now);

            if((sample.generation != surface.generation) || (surface.revision < sample.revision))
            {
                sample.rate.reset_frame_rate();
                sample.generation = surface.generation;
                sample.revision = surface.revision;

                if(surface.available && (surface.revision != 0u))
                {
                    sample.rate.record_frame(captured);
                }
            }
            else if(!surface.available)
            {
                sample.rate.reset_frame_rate();
                sample.revision = surface.revision;
            }
            else if(surface.revision > sample.revision)
            {
                sample.rate.record_frame(captured, surface.revision - sample.revision);
                sample.revision = surface.revision;
            }
        }

        const screen_surface_t &get_screen_surface(uint64_t screen_id)
        {
            auto found = frame_screen_map.find(screen_id);

            if(found == frame_screen_map.end())
            {
                found = frame_screen_map.emplace(screen_id, capture->capture_screen(screen_id)).first;
                record_screen_capture(screen_id, found->second, chrono::steady_clock::now());
            }

            const auto &shape = found->second.cursor.shape;

            if(shape && (!latest_shape || (shape->revision > latest_shape->revision)))
            {
                latest_shape = shape;
            }

            return found->second;
        }

        void discard_unused_screen_list(const screen_node_map_type &removed)
        {
            for(const auto &[id, node_set] : removed)
            {
                bool used = any_of(window_screen_node_map.begin(), window_screen_node_map.end(), [id](const auto &window)
                {
                    return window.second.contains(id);
                });

                if(!used)
                {
                    screen_bitmap_map.erase(id);
                    screen_patch_map.erase(id);

                    if(laser_patch_screen == id)
                    {
                        laser_patch = {};
                        laser_patch_screen.reset();
                    }

                    frame_screen_map.erase(id);
                    screen_capture_sample_map.erase(id);

                    if(capture != nullptr)
                    {
                        capture->release_screen(id);
                    }
                }
            }

            if(screen_capture_sample_map.empty())
            {
                latest_shape.reset();
                uploaded_shape.reset();
                laser_patch = {};
                pointer_compositor.reset();
            }
        }

        void retire_screen_sample(const window_screen_sample_t &sample)
        {
            auto next_state = sample.reported;

            if((next_state.capture_frame_rate > 0.0) || (next_state.render_frame_rate > 0.0))
            {
                next_state.capture_frame_rate = 0.0;
                next_state.render_frame_rate = 0.0;
                screen_state_list.push_back(next_state);
            }
        }

        void update_window_screen_subscription(const window_surface_t &item)
        {
            screen_node_map_type current;

            for(const auto &[node_id, command_list] : item.node_map)
            {
                for(const auto &command : *command_list)
                {
                    if(auto screen_command = dynamic_cast<const draw_screen_command *>(command.get()); screen_command != nullptr)
                    {
                        current[screen_command->SCREEN_ID].insert(node_id);
                    }
                }
            }

            auto &previous = window_screen_node_map[item.id];

            if(current != previous)
            {
                auto &sample_map = window_screen_sample_map[item.id];

                for(const auto &[screen_id, node_set] : current)
                {
                    auto found = previous.find(screen_id);

                    if((found == previous.end()) || (found->second != node_set))
                    {
                        sample_map[screen_id].subscription_changed = true;
                        screen_state_changed = true;
                    }
                }

                for(const auto &[screen_id, node_set] : previous)
                {
                    if(!current.contains(screen_id))
                    {
                        auto removed = sample_map.extract(screen_id);

                        if(removed)
                        {
                            retire_screen_sample(removed.mapped());
                        }
                    }
                }

                previous.swap(current);
                discard_unused_screen_list(current);

                if(sample_map.empty())
                {
                    window_screen_sample_map.erase(item.id);
                }
            }

            window_source_revision_map[item.id] = item.revision;
        }

        bool update_window_screen_state(const window_surface_t &item)
        {
            bool source_changed = !window_source_revision_map.contains(item.id) || (window_source_revision_map.at(item.id) != item.revision);

            if(source_changed)
            {
                update_window_screen_subscription(item);
            }

            auto &previous = window_screen_map[item.id];
            const auto &screen_node_map = window_screen_node_map.at(item.id);
            bool changed = screen_node_map.size() != previous.size();

            for(const auto &[screen_id, node_set] : screen_node_map)
            {
                const auto &surface = get_screen_surface(screen_id);
                auto found = previous.find(screen_id);

                if((((((found == previous.end()) || (found->second.revision != surface.revision)) || (found->second.texture != surface.texture)) || (found->second.available != surface.available)) || (found->second.rotation != surface.rotation)) || ((found->second.cursor.visible || surface.cursor.visible) && (found->second.cursor != surface.cursor)))
                {
                    changed = true;
                }

                auto &sample = window_screen_sample_map.at(item.id).at(screen_id);

                if(((sample.current.available != surface.available) || (sample.current.width != surface.width)) || (sample.current.height != surface.height))
                {
                    sample.rate.reset_frame_rate();
                    screen_state_changed = true;
                }

                sample.current = {item.id, screen_id, surface.available, surface.error_code, surface.width, surface.height};
            }

            return changed;
        }

        void commit_window_screen_state(uint64_t window)
        {
            unordered_map<uint64_t, screen_surface_t> current;

            for(const auto &[screen_id, node_set] : window_screen_node_map.at(window))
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
            render_target_t replacement;
            replacement.byte_count = get_texture_byte_count(width, height);
            D3D11_TEXTURE2D_DESC description{};
            description.Width = static_cast<uint32_t>(width);
            description.Height = static_cast<uint32_t>(height);
            description.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
            description.ArraySize = TEXTURE_ARRAY_SIZE;
            description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            description.SampleDesc.Count = TEXTURE_SAMPLE_COUNT;
            description.Usage = D3D11_USAGE_DEFAULT;
            description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            CHECK_HRESULT(gpu->CreateTexture2D(&description, nullptr, (&replacement.drawing_texture)), ALLOCATE_WINDOW_TEXTURE_OPERATION);
            ComPtr<IDXGISurface> dxgi;
            CHECK_HRESULT(replacement.drawing_texture.As(&dxgi), QUERY_WINDOW_SURFACE_OPERATION);
            D2D1_BITMAP_PROPERTIES1 bitmap_property = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(description.Format, D2D1_ALPHA_MODE_PREMULTIPLIED));
            CHECK_HRESULT(drawing->CreateBitmapFromDxgiSurface(dxgi.Get(), &bitmap_property, (&replacement.bitmap)), CREATE_WINDOW_TARGET_OPERATION);
            description.MipLevels = 0u;
            description.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            ComPtr<ID3D11Texture2D> submission_texture;
            CHECK_HRESULT(gpu->CreateTexture2D(&description, nullptr, (&submission_texture)), ALLOCATE_WINDOW_MIP_TEXTURE_OPERATION);
            CHECK_HRESULT(gpu->CreateShaderResourceView(submission_texture.Get(), nullptr, (&replacement.mip_view)), CREATE_WINDOW_MIP_VIEW_OPERATION);
            submission_texture->GetDesc(&description);

            for(uint32_t level = 0u;level < description.MipLevels;level++)
            {
                size_t byte_count = get_texture_byte_count(width, height);
                REQUIRE(byte_count <= (numeric_limits<size_t>::max() - replacement.byte_count), error_key_t::texture_address_range);
                replacement.byte_count += byte_count;
                width = max(size_t{1u}, width / size_t{2u});
                height = max(size_t{1u}, height / size_t{2u});
            }

            replacement.submission_texture = share_texture(move(submission_texture));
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

            if(!text.empty())
            {
                DWRITE_TEXT_RANGE range{0u, get_text_size(text)};
                CHECK_HRESULT(layout->SetUnderline(command.FONT.underline, range), "IDWriteTextLayout::SetUnderline");
                CHECK_HRESULT(layout->SetStrikethrough(command.FONT.strikethrough, range), "IDWriteTextLayout::SetStrikethrough");
            }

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
            auto key = make_tuple(u32string_view(command.TEXT), u32string_view(face.family), face.size, face.bold, face.italic, face.underline, face.strikethrough, width, height, command.CENTER);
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

            current.emplace(layout_key_t{command.TEXT, face.family, face.size, face.bold, face.italic, face.underline, face.strikethrough, width, height, command.CENTER}, layout);
            return layout;
        }

        void draw_text(const draw_text_command &command, IDWriteTextLayout *layout)
        {
            brush->SetColor(convert_to_d2d_color(command.COLOR));
            drawing->PushAxisAlignedClip(convert_to_d2d_rectangle(command.RECTANGLE), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            drawing->DrawTextLayout(D2D1::Point2F(convert_to_d2d_scalar(command.RECTANGLE.left), convert_to_d2d_scalar(command.RECTANGLE.top)), layout, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
            drawing->PopAxisAlignedClip();
        }

        void append_rich_highlight(rich_layout_t &result, const DWRITE_TEXT_RANGE &range, uint32_t color)
        {
            uint32_t count = 0u;
            HRESULT status = result.layout->HitTestTextRange(range.startPosition, range.length, 0.0f, 0.0f, nullptr, 0u, &count);

            if(status != HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER))
            {
                CHECK_HRESULT(status, "IDWriteTextLayout::HitTestTextRange(count)");
            }

            if(count == 0u)
            {
                return;
            }

            vector<DWRITE_HIT_TEST_METRICS> box_list(count);
            CHECK_HRESULT(result.layout->HitTestTextRange(range.startPosition, range.length, 0.0f, 0.0f, box_list.data(), count, &count), "IDWriteTextLayout::HitTestTextRange");

            for(uint32_t index = 0u;index < count;index++)
            {
                const auto &box = box_list[index];

                if((box.width > 0.0f) && (box.height > 0.0f))
                {
                    result.highlight_list.emplace_back(D2D1::RectF(box.left, box.top, box.left + box.width, box.top + box.height), color);
                }
            }
        }

        shared_ptr<const rich_layout_t> create_rich_layout(const draw_rich_text_command &command, float width, float height)
        {
            wstring text;
            vector<DWRITE_TEXT_RANGE> range_list;
            range_list.reserve(command.RICH_TEXT_LIST.size());
            bool previous_cr = false;

            for(const auto &run : command.RICH_TEXT_LIST)
            {
                uint32_t start = get_text_size(text);
                auto segment = convert_u32str_to_wstr(run.text);

                if(command.MULTILINE)
                {
                    text += segment;
                }
                else
                {
                    for(wchar_t character : segment)
                    {
                        if((character != L'\n') || !previous_cr)
                        {
                            text += ((character == L'\r') || (character == L'\n')) ? L' ' : character;
                        }

                        previous_cr = character == L'\r';
                    }
                }

                range_list.push_back({start, get_text_size(text) - start});
            }

            auto result = make_shared<rich_layout_t>();
            auto format = get_text_format(command.FONT);
            auto &layout = result->layout;
            CHECK_HRESULT(writing->CreateTextLayout(text.c_str(), get_text_size(text), format.Get(), width, height, layout.GetAddressOf()), LAYOUT_TEXT_OPERATION);
            auto horizontal = (command.HORIZONTAL_ALIGNMENT == horizontal_alignment_t::center) ? DWRITE_TEXT_ALIGNMENT_CENTER : ((command.HORIZONTAL_ALIGNMENT == horizontal_alignment_t::right) ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
            auto vertical = (command.VERTICAL_ALIGNMENT == vertical_alignment_t::center) ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : ((command.VERTICAL_ALIGNMENT == vertical_alignment_t::bottom) ? DWRITE_PARAGRAPH_ALIGNMENT_FAR : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
            CHECK_HRESULT(layout->SetTextAlignment(horizontal), "IDWriteTextLayout::SetTextAlignment");
            CHECK_HRESULT(layout->SetParagraphAlignment(vertical), "IDWriteTextLayout::SetParagraphAlignment");
            CHECK_HRESULT(layout->SetWordWrapping(command.MULTILINE ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP), "IDWriteTextLayout::SetWordWrapping");
            unordered_map<uint32_t, ComPtr<ID2D1SolidColorBrush>> effect_map;

            for(size_t index = 0u;index < range_list.size();index++)
            {
                const auto &range = range_list[index];

                if(range.length == 0u)
                {
                    continue;
                }

                const auto &run = command.RICH_TEXT_LIST[index];
                const auto &face = run.font;

                if(face.family)
                {
                    auto family = convert_u32str_to_wstr(*face.family);
                    CHECK_HRESULT(layout->SetFontFamilyName(family.c_str(), range), "IDWriteTextLayout::SetFontFamilyName");
                }

                if(face.size)
                {
                    CHECK_HRESULT(layout->SetFontSize(static_cast<float>(*face.size), range), "IDWriteTextLayout::SetFontSize");
                }

                if(face.bold)
                {
                    CHECK_HRESULT(layout->SetFontWeight((*face.bold) ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, range), "IDWriteTextLayout::SetFontWeight");
                }

                if(face.italic)
                {
                    CHECK_HRESULT(layout->SetFontStyle((*face.italic) ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, range), "IDWriteTextLayout::SetFontStyle");
                }

                CHECK_HRESULT(layout->SetUnderline(face.underline.value_or(command.FONT.underline), range), "IDWriteTextLayout::SetUnderline");
                CHECK_HRESULT(layout->SetStrikethrough(face.strikethrough.value_or(command.FONT.strikethrough), range), "IDWriteTextLayout::SetStrikethrough");

                if(run.foreground_color)
                {
                    auto &effect = effect_map[*run.foreground_color];

                    if(!effect)
                    {
                        CHECK_HRESULT(drawing->CreateSolidColorBrush(convert_to_d2d_color(*run.foreground_color), effect.GetAddressOf()), CREATE_TEXT_BRUSH_OPERATION);
                    }

                    CHECK_HRESULT(layout->SetDrawingEffect(effect.Get(), range), "IDWriteTextLayout::SetDrawingEffect");
                }
            }

            for(size_t index = 0u;index < range_list.size();index++)
            {
                auto color = command.RICH_TEXT_LIST[index].background_color;

                if(color && (range_list[index].length > 0u))
                {
                    append_rich_highlight(*result, range_list[index], *color);
                }
            }

            return result;
        }

        shared_ptr<const rich_layout_t> get_rich_layout(const draw_rich_text_command &command)
        {
            float width = convert_to_d2d_scalar(max(MINIMUM_TEXT_LAYOUT_EXTENT, command.RECTANGLE.width));
            float height = convert_to_d2d_scalar(max(MINIMUM_TEXT_LAYOUT_EXTENT, command.RECTANGLE.height));
            const auto &face = command.FONT;
            size_t remaining = MAXIMUM_CACHED_TEXT_LENGTH;

            if((command.RICH_TEXT_LIST.size() > MAXIMUM_CACHED_RUN_COUNT) || (face.family.size() > remaining))
            {
                return create_rich_layout(command, width, height);
            }

            remaining -= face.family.size();

            for(const auto &run : command.RICH_TEXT_LIST)
            {
                if(run.text.size() > remaining)
                {
                    return create_rich_layout(command, width, height);
                }

                remaining -= run.text.size();

                if(run.font.family)
                {
                    if(run.font.family->size() > remaining)
                    {
                        return create_rich_layout(command, width, height);
                    }

                    remaining -= run.font.family->size();
                }
            }

            rich_layout_key_t key{face.family, face.size, face.bold, face.italic, face.underline, face.strikethrough, width, height, command.MULTILINE, command.HORIZONTAL_ALIGNMENT, command.VERTICAL_ALIGNMENT, command.RICH_TEXT_LIST};

            if(auto match = rich_layout_cache.find(key); match != rich_layout_cache.end())
            {
                return match->second;
            }

            auto result = create_rich_layout(command, width, height);

            if(rich_layout_cache.size() >= MAXIMUM_RICH_LAYOUT_COUNT)
            {
                rich_layout_cache.clear();
            }

            return rich_layout_cache.emplace(move(key), move(result)).first->second;
        }

        void draw_rich_text(const draw_rich_text_command &command)
        {
            auto layout = get_rich_layout(command);
            float left = convert_to_d2d_scalar(command.RECTANGLE.left);
            float top = convert_to_d2d_scalar(command.RECTANGLE.top);
            drawing->PushAxisAlignedClip(convert_to_d2d_rectangle(command.RECTANGLE), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

            for(const auto &[box, color] : layout->highlight_list)
            {
                brush->SetColor(convert_to_d2d_color(color));
                drawing->FillRectangle(D2D1::RectF(left + box.left, top + box.top, left + box.right, top + box.bottom), brush.Get());
            }

            brush->SetColor(convert_to_d2d_color(command.FOREGROUND_COLOR));
            drawing->DrawTextLayout(D2D1::Point2F(left, top), layout->layout.Get(), brush.Get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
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

        ID2D1Bitmap1 *get_screen_bitmap(screen_bitmap_t &cached, const shared_ptr<void> &image)
        {
            if((cached.texture != image) || !cached.bitmap)
            {
                ComPtr<IDXGISurface> source;
                auto texture = static_cast<ID3D11Texture2D *>(image.get());
                CHECK_HRESULT(texture->QueryInterface(IID_PPV_ARGS(&source)), QUERY_WINDOW_SURFACE_OPERATION);
                auto property = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
                ComPtr<ID2D1Bitmap1> bitmap;
                CHECK_HRESULT(drawing->CreateBitmapFromDxgiSurface(source.Get(), &property, (&bitmap)), CREATE_WINDOW_TARGET_OPERATION);
                cached.texture = image;
                cached.bitmap = move(bitmap);
            }

            return cached.bitmap.Get();
        }

        void prepare_cursor_patch(cursor_patch_t &slot, const screen_surface_t &surface, const screen_cursor_t &cursor)
        {
            if((((slot.desktop == surface.texture) && (slot.revision == surface.revision)) && (slot.rotation == surface.rotation)) && (slot.cursor == cursor))
            {
                return;
            }

            if(!pointer_compositor)
            {
                pointer_compositor = make_unique<screen_pointer>(get_capture_device());
            }

            if(uploaded_shape != cursor.shape)
            {
                CHECK_HRESULT(static_cast<HRESULT>(pointer_compositor->update_image(*cursor.shape)), CREATE_IMAGE_BITMAP_OPERATION);
                uploaded_shape = cursor.shape;
            }

            CHECK_HRESULT(static_cast<HRESULT>(pointer_compositor->compose_patch(surface.texture, cursor.left, cursor.top, surface.rotation, slot.patch)), DRAW_WINDOW_OPERATION);
            slot.desktop = surface.texture;
            slot.revision = surface.revision;
            slot.rotation = surface.rotation;
            slot.cursor = cursor;
        }

        static D2D1::Matrix3x2F get_screen_transform(const screen_surface_t &surface, const D2D1_RECT_F &rectangle)
        {
            float x = (rectangle.right - rectangle.left) / static_cast<float>(surface.width);
            float y = (rectangle.bottom - rectangle.top) / static_cast<float>(surface.height);

            if(surface.rotation == DXGI_MODE_ROTATION_ROTATE90)
            {
                return {0.0f, y, -x, 0.0f, rectangle.right, rectangle.top};
            }

            if(surface.rotation == DXGI_MODE_ROTATION_ROTATE180)
            {
                return {-x, 0.0f, 0.0f, -y, rectangle.right, rectangle.bottom};
            }

            if(surface.rotation == DXGI_MODE_ROTATION_ROTATE270)
            {
                return {0.0f, -y, x, 0.0f, rectangle.left, rectangle.bottom};
            }

            return {x, 0.0f, 0.0f, y, rectangle.left, rectangle.top};
        }

        void draw_screen(const draw_screen_command &command)
        {
            const auto &surface = get_screen_surface(command.SCREEN_ID);

            if((!surface.available || !surface.texture) || ((surface.width == 0u) || (surface.height == 0u)))
            {
                screen_bitmap_map.erase(command.SCREEN_ID);
                screen_patch_map.erase(command.SCREEN_ID);
                return;
            }

            auto bitmap = get_screen_bitmap(screen_bitmap_map[command.SCREEN_ID], surface.texture);
            auto dimensions = bitmap->GetPixelSize();
            bool laser = laser_cursor && (laser_cursor->command == &command);
            const auto &cursor = laser ? laser_cursor->cursor : surface.cursor;
            ID2D1Bitmap1 *pointer_bitmap = nullptr;
            D2D1_RECT_F pointer_destination{};
            D2D1_RECT_F pointer_source{};

            if(cursor.visible && cursor.shape)
            {
                auto &slot = laser ? laser_patch : screen_patch_map[command.SCREEN_ID];

                if(laser)
                {
                    laser_patch_screen = command.SCREEN_ID;
                }

                prepare_cursor_patch(slot, surface, cursor);
                const auto &patch = slot.patch;

                if((patch.left < patch.right) && (patch.top < patch.bottom))
                {
                    pointer_bitmap = get_screen_bitmap(slot.bitmap, patch.texture);
                    pointer_destination = D2D1::RectF(static_cast<float>(patch.left), static_cast<float>(patch.top), static_cast<float>(patch.right), static_cast<float>(patch.bottom));
                    pointer_source = D2D1::RectF(0.0f, 0.0f, static_cast<float>(patch.right - patch.left), static_cast<float>(patch.bottom - patch.top));
                }
            }
            else if(!laser)
            {
                screen_patch_map.erase(command.SCREEN_ID);
            }

            auto rectangle = convert_to_d2d_rectangle(command.RECTANGLE);
            auto desktop = D2D1::RectF(0.0f, 0.0f, static_cast<float>(dimensions.width), static_cast<float>(dimensions.height));
            bool same_size = ((rectangle.right - rectangle.left) == static_cast<float>(surface.width)) && ((rectangle.bottom - rectangle.top) == static_cast<float>(surface.height));
            auto interpolation = same_size ? D2D1_INTERPOLATION_MODE_LINEAR : D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC;
            D2D1::Matrix3x2F original;
            drawing->GetTransform(&original);
            drawing->SetTransform(get_screen_transform(surface, rectangle) * original);
            drawing->DrawBitmap(bitmap, &desktop, 1.0f, interpolation, nullptr, nullptr);

            if(pointer_bitmap != nullptr)
            {
                drawing->DrawBitmap(pointer_bitmap, &pointer_destination, 1.0f, interpolation, &pointer_source, nullptr);
            }

            drawing->SetTransform(original);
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

                void draw_rich_text(const draw_rich_text_command &command) override
                {
                    renderer.draw_rich_text(command);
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
            screen_capture_sample_map.clear();

            for(auto &[window, sample_map] : window_screen_sample_map)
            {
                for(auto &[screen_id, sample] : sample_map)
                {
                    sample.current = {window, screen_id};
                    sample.rate.reset_frame_rate();
                }
            }

            screen_state_changed = true;
            screen_bitmap_map.clear();
            screen_patch_map.clear();
            window_laser_map.clear();
            laser_cursor.reset();
            laser_patch = {};
            laser_patch_screen.reset();
            uploaded_shape.reset();
            latest_shape.reset();
            pointer_compositor.reset();
            layout_cache = {};
            rich_layout_cache.clear();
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

        bool prepare_frame(const service_frame_t *frame)
        {
            frame_screen_map.clear();
            frame_pointer_list = {};

            if(frame != nullptr)
            {
                const array HAND_LIST{U"left", U"right"};

                for(size_t index = 0u;index < HAND_LIST.size();index++)
                {
                    if(auto found = frame->pointer_map.find(HAND_LIST[index]); found != frame->pointer_map.end())
                    {
                        frame_pointer_list[index] = {found->second.hover, found->second.capture};
                    }
                }
            }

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
            if(!gpu)
            {
                return {};
            }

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
            laser_cursor = get_laser_cursor(item);
            auto previous_laser = window_laser_map.find(item.id);
            bool laser_changed = (previous_laser == window_laser_map.end()) ? laser_cursor.has_value() : (!laser_cursor || (previous_laser->second != (*laser_cursor)));

            if(((changed || (surface.revision != item.revision)) || screen_changed) || laser_changed)
            {
                auto &target = target_map[item.id];
                auto &back = staging_target_map[item.id];
                // A queued screenshot retains the rendered generation until its GPU copy is scheduled.

                if((back.submission_texture.use_count() > 1L) || !is_texture_size(back.submission_texture, width, height))
                {
                    auto replacement = create_target(width, height);
                    allocated = (allocated - back.byte_count) + replacement.byte_count;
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
                auto submission_texture = static_cast<ID3D11Texture2D *>(back.submission_texture.get());
                gpu_context->CopySubresourceRegion(submission_texture, 0u, 0u, 0u, 0u, back.drawing_texture.Get(), 0u, nullptr);
                gpu_context->GenerateMips(back.mip_view.Get());
                gpu_context->Flush();
                check_device();
                swap(target, back);
                surface.texture = target.submission_texture;

                if(changed && back.submission_texture)
                {
                    allocated -= back.byte_count;
                    back = {};
                }

                surface.revision = item.revision;
                surface_generation++;
                surface.generation = surface_generation;
                commit_window_screen_state(item.id);

                if(laser_cursor)
                {
                    window_laser_map.insert_or_assign(item.id, *laser_cursor);
                }
                else
                {
                    window_laser_map.erase(item.id);
                }
            }

            return surface;
        }

        shared_ptr<void> get_rendered_texture(uint64_t window) const
        {
            auto found = surface_map.find(window);
            return (found == surface_map.end()) ? shared_ptr<void>{} : found->second.texture;
        }

        void discard(uint64_t window)
        {
            surface_map.erase(window);
            auto target = target_map.find(window);

            if(target != target_map.end())
            {
                allocated -= target->second.byte_count;
                target_map.erase(target);
            }

            auto back = staging_target_map.find(window);

            if(back != staging_target_map.end())
            {
                allocated -= back->second.byte_count;
                staging_target_map.erase(back);
            }

            window_node_cache.erase(window);
            window_screen_map.erase(window);
            window_laser_map.erase(window);

            if(auto removed = window_screen_sample_map.extract(window); removed)
            {
                for(const auto &[screen_id, sample] : removed.mapped())
                {
                    retire_screen_sample(sample);
                }
            }

            if(auto removed = window_screen_node_map.extract(window); removed)
            {
                discard_unused_screen_list(removed.mapped());
            }

            window_source_revision_map.erase(window);

            if(surface_map.empty())
            {
                layout_cache = {};
                rich_layout_cache.clear();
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

        void record_window_submission(uint64_t window, chrono::steady_clock::time_point now)
        {
            auto found = window_screen_sample_map.find(window);

            if(found == window_screen_sample_map.end())
            {
                return;
            }

            for(auto &[screen_id, sample] : found->second)
            {
                if(sample.current.available)
                {
                    sample.rate.record_frame(now);
                }
            }
        }

        vector<screen_state_t> take_screen_state_list(chrono::steady_clock::time_point now)
        {
            bool report_rate = now >= next_screen_report;

            if(report_rate)
            {
                next_screen_report = now + screen_frame_rate::REPORT_INTERVAL;
            }

            if(report_rate || screen_state_changed)
            {
                screen_state_changed = false;

                for(auto &[window, sample_map] : window_screen_sample_map)
                {
                    for(auto &[screen_id, sample] : sample_map)
                    {
                        auto next_state = sample.current;
                        const auto &reported = sample.reported;
                        bool metadata_changed = ((next_state.available != reported.available) || (next_state.width != reported.width)) || (next_state.height != reported.height);

                        if(next_state.available)
                        {
                            if(report_rate)
                            {
                                next_state.capture_frame_rate = screen_capture_sample_map.at(screen_id).rate.get_frame_rate(now);
                                next_state.render_frame_rate = sample.rate.get_frame_rate(now);
                            }
                            else if(!metadata_changed)
                            {
                                next_state.capture_frame_rate = reported.capture_frame_rate;
                                next_state.render_frame_rate = reported.render_frame_rate;
                            }
                        }

                        bool rate_changed = (abs(next_state.capture_frame_rate - reported.capture_frame_rate) >= screen_frame_rate::REPORT_THRESHOLD) || (abs(next_state.render_frame_rate - reported.render_frame_rate) >= screen_frame_rate::REPORT_THRESHOLD);

                        if((sample.subscription_changed || metadata_changed) || rate_changed)
                        {
                            screen_state_list.push_back(next_state);
                            sample.reported = next_state;
                            sample.subscription_changed = false;
                        }
                    }
                }
            }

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
            description.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
            description.Usage = D3D11_USAGE_STAGING;
            description.BindFlags = 0u;
            description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            description.MiscFlags = 0u;
            ComPtr<ID3D11Texture2D> copy;
            CHECK_HRESULT(gpu->CreateTexture2D(&description, nullptr, (&copy)), CREATE_READBACK_TEXTURE_OPERATION);
            gpu_context->CopySubresourceRegion(copy.Get(), 0u, 0u, 0u, 0u, native_texture, 0u, nullptr);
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

bool graphics_renderer::prepare_frame(const service_frame_t *frame)
{
    if(state->is_recovery_pending())
    {
        state->set_capture(nullptr);
        capture.reset();
    }

    bool ready = state->prepare_frame(frame);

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

shared_ptr<void> graphics_renderer::get_rendered_texture(uint64_t window) const
{
    return state->get_rendered_texture(window);
}

void graphics_renderer::record_window_submission(uint64_t window)
{
    state->record_window_submission(window, chrono::steady_clock::now());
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
    return state->take_screen_state_list(chrono::steady_clock::now());
}

vector<screen_info_t> graphics_renderer::get_screen_list() const
{
    return capture ? capture->get_screen_list() : vector<screen_info_t>{};
}

shared_ptr<screen_helper_client> graphics_renderer::get_screen_helper() const
{
    return capture ? capture->get_screen_helper() : nullptr;
}

bool graphics_renderer::get_screen_helper_active() const
{
    return capture && capture->get_helper_active();
}

bool graphics_renderer::send_screen_pointer(uint64_t screen_id, double horizontal, double vertical, string_view action, int64_t steps, bool horizontal_scroll)
{
    return capture && capture->send_pointer(screen_id, horizontal, vertical, action, steps, horizontal_scroll);
}

bool graphics_renderer::send_screen_keyboard(uint64_t screen_id, const desktop_keyboard_command_t &command, string_view value)
{
    return capture && capture->send_keyboard(screen_id, command, value);
}

#undef CHECK_HRESULT