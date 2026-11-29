#include "overlay_manager.h"
#include "driver/graphics/graphics_error.h"
#include "localization/error_language.h"
#include "common/text_encoding.h"
#include "check_vr.h"
#include "driver/process/application_environment.h"
#include "geometry/curve_segment.h"
#include <openvr.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <numbers>
#include <new>
#include <optional>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

using namespace std;

class overlay_manager::implementation
{
    private:
        friend class overlay_manager;
        friend class overlay_recovery_probe;
        friend class graphics_audit_beam_probe;
        static constexpr size_t WORLD_MARKER_EDGE = 65u;
        static constexpr size_t WORLD_MARKER_HALF_STROKE = 2u;
        static constexpr double WORLD_MARKER_WIDTH = 0.14;

        struct beam_geometry_t
        {
            vr::HmdMatrix34_t transform;
            float length;
            float aspect;
        };

        struct dot_geometry_t
        {
            vr::HmdMatrix34_t transform;
            double width;
        };

        vr::IVROverlay *overlay;
        function<vr::EVROverlayError(const char *, const char *, vr::VROverlayHandle_t *)> create_overlay;
        function<vr::EVROverlayError(vr::VROverlayHandle_t)> set_input;
        function<vr::EVROverlayError(vr::VROverlayHandle_t)> set_alpha;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, const vr::VRTextureBounds_t *)> set_texture_bounds;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, uint32_t)> set_order;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, float)> set_native_width;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, float)> set_native_curvature;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, float)> set_native_texel_aspect;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, const vr::HmdMatrix34_t *)> set_native_transform;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, bool)> set_native_visible;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, const vr::Texture_t *)> submit_texture;
        function<void()> flush_command_list;
        function<void(vr::VROverlayHandle_t)> destroy_overlay;
        function<void(vr::VROverlayHandle_t)> release_texture;

        static bool is_same_transform(const vr::HmdMatrix34_t &left, const vr::HmdMatrix34_t &right) noexcept
        {
            return ranges::equal(left.m, right.m, [](const auto &left_row, const auto &right_row)
            {
                return ranges::equal(left_row, right_row);
            });
        }

        static vr::HmdMatrix34_t get_back_transform(const vr::HmdMatrix34_t &front) noexcept
        {
            auto back = front;

            for(size_t row = 0u;row < std::size(back.m);row++)
            {
                back.m[row][0u] = -back.m[row][0u];
                back.m[row][2u] = -back.m[row][2u];
            }

            return back;
        }

        static vec3_t get_world_vector(const vr::HmdMatrix34_t &transform, const vec3_t &value) noexcept
        {
            return vec3_t{((static_cast<double>(transform.m[0u][0u]) * value.x) + (static_cast<double>(transform.m[0u][1u]) * value.y)) + (static_cast<double>(transform.m[0u][2u]) * value.z), ((static_cast<double>(transform.m[1u][0u]) * value.x) + (static_cast<double>(transform.m[1u][1u]) * value.y)) + (static_cast<double>(transform.m[1u][2u]) * value.z), ((static_cast<double>(transform.m[2u][0u]) * value.x) + (static_cast<double>(transform.m[2u][1u]) * value.y)) + (static_cast<double>(transform.m[2u][2u]) * value.z)};
        }

        static vec3_t get_world_point(const vr::HmdMatrix34_t &transform, const vec3_t &value) noexcept
        {
            return get_world_vector(transform, value) + vec3_t{transform.m[0u][3u], transform.m[1u][3u], transform.m[2u][3u]};
        }

        static const surface_hit_t *get_laser_hit(const surface_pointer_t &pointer)
        {
            if(pointer.capture && (!pointer.hover || (pointer.hover->window != pointer.capture->window)))
            {
                return &(*pointer.capture);
            }

            return pointer.hover ? &(*pointer.hover) : nullptr;
        }

        static optional<dot_geometry_t> get_dot_geometry(const service_frame_t &frame, const surface_pointer_t &pointer)
        {
            auto hit = get_laser_hit(pointer);

            if(!frame.head || ((hit == nullptr) || (!isfinite(hit->distance) || (hit->distance <= 0.0))))
            {
                return {};
            }

            auto found = ranges::find_if(frame.window_list, [hit](const surface_frame_t &entry)
            {
                return entry.surface->id == hit->window;
            });

            if((found == frame.window_list.end()) || (found->surface->width == 0u))
            {
                return {};
            }

            double horizontal = ((hit->left / static_cast<double>(found->surface->width)) - 0.5) * found->physical_width;
            double angle = found->surface->curvature * horizontal;
            auto rotation = found->transform.rotation;
            auto x = rotation.rotate({cos(angle), 0.0, sin(angle)});
            auto y = rotation.rotate({0.0, 1.0, 0.0});
            auto normal = x.calculate_cross_product(y);

            if(normal.calculate_dot_product(pointer.direction) > 0.0)
            {
                normal = normal * -1.0;
                x = x * -1.0;
            }

            auto contact = pointer.origin + (pointer.direction * hit->distance);
            auto center = contact + (normal * DOT_SURFACE_OFFSET);
            double width = clamp((frame.head->position - contact).get_length() * DOT_WIDTH_PER_METER, DOT_MINIMUM_WIDTH, DOT_MAXIMUM_WIDTH);
            return dot_geometry_t{openvr_runtime::get_matrix(center, x, y, normal), width};
        }

        static vector<uint8_t> create_dot_pixel_list()
        {
            static constexpr double CORE_EDGE = 0.68;
            static constexpr double WHITE_EDGE = 0.82;
            static constexpr double HALO_EDGE = 0.98;
            static constexpr double HALO_OPACITY = 0.26;
            vector<uint8_t> pixel_list((DOT_TEXTURE_EDGE * DOT_TEXTURE_EDGE) * TEXTURE_PIXEL_BYTE_COUNT);
            double half = static_cast<double>(DOT_TEXTURE_EDGE) * 0.5;

            for(size_t y = 0u;y < DOT_TEXTURE_EDGE;y++)
            {
                for(size_t x = 0u;x < DOT_TEXTURE_EDGE;x++)
                {
                    double radius = hypot((static_cast<double>(x) + 0.5) - half, (static_cast<double>(y) + 0.5) - half) / half;
                    double white = clamp((WHITE_EDGE - radius) / (WHITE_EDGE - CORE_EDGE), 0.0, 1.0);
                    double halo = clamp((HALO_EDGE - radius) / (HALO_EDGE - WHITE_EDGE), 0.0, 1.0) * HALO_OPACITY;
                    double alpha = white + ((1.0 - white) * halo);
                    size_t offset = ((y * DOT_TEXTURE_EDGE) + x) * TEXTURE_PIXEL_BYTE_COUNT;
                    uint8_t color = (alpha > 0.0) ? static_cast<uint8_t>((white / alpha) * static_cast<double>(COLOR_CHANNEL_MAXIMUM)) : uint8_t{0u};
                    pixel_list[offset] = color;
                    pixel_list[offset + GREEN_CHANNEL_OFFSET] = color;
                    pixel_list[offset + RED_CHANNEL_OFFSET] = color;
                    pixel_list[offset + ALPHA_CHANNEL_OFFSET] = static_cast<uint8_t>(alpha * static_cast<double>(COLOR_CHANNEL_MAXIMUM));
                }
            }

            return pixel_list;
        }

        static vector<uint8_t> create_world_marker_pixel_list()
        {
            vector<uint8_t> pixel_list((WORLD_MARKER_EDGE * WORLD_MARKER_EDGE) * TEXTURE_PIXEL_BYTE_COUNT);
            constexpr size_t CENTER = WORLD_MARKER_EDGE / size_t{2u};
            constexpr size_t FIRST_STROKE_PIXEL = CENTER - WORLD_MARKER_HALF_STROKE;
            constexpr size_t LAST_STROKE_PIXEL = CENTER + WORLD_MARKER_HALF_STROKE;

            for(size_t row = 0u;row < WORLD_MARKER_EDGE;row++)
            {
                for(size_t column = 0u;column < WORLD_MARKER_EDGE;column++)
                {
                    if(((row >= FIRST_STROKE_PIXEL) && (row <= LAST_STROKE_PIXEL)) || ((column >= FIRST_STROKE_PIXEL) && (column <= LAST_STROKE_PIXEL)))
                    {
                        size_t offset = ((row * WORLD_MARKER_EDGE) + column) * TEXTURE_PIXEL_BYTE_COUNT;
                        pixel_list[offset + RED_CHANNEL_OFFSET] = COLOR_CHANNEL_MAXIMUM;
                        pixel_list[offset + ALPHA_CHANNEL_OFFSET] = COLOR_CHANNEL_MAXIMUM;
                    }
                }
            }

            return pixel_list;
        }

        static optional<pose_t> get_world_marker_pose(const service_frame_t &frame)
        {
            if(!frame.world_origin_marker || !frame.head)
            {
                return {};
            }

            return pose_t{frame.world_origin_marker->position, frame.world_origin_marker->rotation.get_normalized()};
        }

        static optional<beam_geometry_t> get_beam_geometry(const optional<pose_t> &head, const surface_pointer_t &pointer)
        {
            if(!head || ((!pointer.hover && !pointer.capture) && !pointer.beam_target))
            {
                return {};
            }

            auto target = get_laser_hit(pointer);

            if(target == nullptr)
            {
                target = &(*pointer.beam_target);
            }

            double length = target->distance - BEAM_TARGET_OFFSET;

            if(length < MINIMUM_BEAM_LENGTH)
            {
                return {};
            }

            REQUIRE(isfinite(length) && (length <= static_cast<double>(numeric_limits<float>::max())), error_key_t::finite_number_required, "beam length");
            vec3_t start = pointer.origin;
            vec3_t end = start + (pointer.direction * length);
            vec3_t x = (end - start).get_normalized();
            vec3_t center = (start + end) * 0.5;
            vec3_t head_direction = head->position - center;
            vec3_t normal = head_direction - (x * x.calculate_dot_product(head_direction));

            if(normal.get_length() <= numeric_limits<double>::epsilon())
            {
                vec3_t seed = (abs(x.z) <= BEAM_NORMAL_AXIS_THRESHOLD) ? vec3_t{0.0, 0.0, 1.0} : vec3_t{0.0, 1.0, 0.0};
                normal = seed - (x * x.calculate_dot_product(seed));
            }

            vec3_t z = normal.get_normalized();
            vec3_t y = z.calculate_cross_product(x).get_normalized();
            return beam_geometry_t{openvr_runtime::get_matrix(center, x, y, z), static_cast<float>(length), static_cast<float>(clamp(length / (BEAM_THICKNESS_SCALE * BEAM_BASE_THICKNESS), MINIMUM_BEAM_ASPECT, MAXIMUM_BEAM_ASPECT))};
        }

    public:
        static constexpr chrono::milliseconds INITIAL_RETRY_DELAY{250};
        static constexpr chrono::milliseconds MAXIMUM_RETRY_DELAY{4000};

        struct overlay_surface_t
        {
            vr::VROverlayHandle_t handle = vr::k_ulOverlayHandleInvalid;
            uint64_t generation = 0u;
            optional<float> width;
            optional<float> curvature;
            bool curvature_may_be_applied = false;
            optional<float> texel_aspect;
            optional<vr::VRTextureBounds_t> texture_bounds;
            optional<vr::HmdMatrix34_t> transform;
            optional<uint32_t> sort_order;
            optional<bool> visible;
            optional<uint64_t> failed_revision;
            chrono::steady_clock::time_point next_retry{};
            chrono::milliseconds retry_delay = INITIAL_RETRY_DELAY;
        };

        struct window_surface_t
        {
            string key;
            string name;
            overlay_surface_t front;
            overlay_surface_t back;
            vector<overlay_surface_t> back_segment_list;
            bool submitted = false;
        };

        chrono::steady_clock::time_point next_render_retry{};
        uint64_t graphics_generation = 0u;
        unordered_map<uint64_t, window_surface_t> panel_map;
        unordered_map<u32string, overlay_surface_t> beam_map;
        unordered_map<u32string, overlay_surface_t> dot_map;
        overlay_surface_t world_marker;
        shared_ptr<void> world_marker_texture;
        const quat_t POINTER_PITCH_ROTATION = quat_t::create_from_euler(vec3_t{POINTER_PITCH_DEGREE, 0.0, 0.0});
        unordered_map<u32string, pointer_pose_state_t> pointer_pose_map;
        array<bool, 2u> interaction_state{};

        explicit implementation(vr::IVROverlay *overlay) : overlay(overlay)
        {
            create_overlay = [overlay](const char *key, const char *name, vr::VROverlayHandle_t *handle)
            {
                return overlay->CreateOverlay(key, name, handle);
            };

            set_input = [overlay](vr::VROverlayHandle_t handle)
            {
                return overlay->SetOverlayInputMethod(handle, vr::VROverlayInputMethod_None);
            };

            set_alpha = [overlay](vr::VROverlayHandle_t handle)
            {
                return overlay->SetOverlayFlag(handle, vr::VROverlayFlags_IsPremultiplied, true);
            };

            set_texture_bounds = [overlay](vr::VROverlayHandle_t handle, const vr::VRTextureBounds_t *bounds)
            {
                return overlay->SetOverlayTextureBounds(handle, bounds);
            };

            set_order = [overlay](vr::VROverlayHandle_t handle, uint32_t order)
            {
                return overlay->SetOverlaySortOrder(handle, order);
            };

            set_native_width = [overlay](vr::VROverlayHandle_t handle, float width)
            {
                return overlay->SetOverlayWidthInMeters(handle, width);
            };

            set_native_curvature = [overlay](vr::VROverlayHandle_t handle, float curvature)
            {
                return overlay->SetOverlayCurvature(handle, curvature);
            };

            set_native_texel_aspect = [overlay](vr::VROverlayHandle_t handle, float aspect)
            {
                return overlay->SetOverlayTexelAspect(handle, aspect);
            };

            set_native_transform = [overlay](vr::VROverlayHandle_t handle, const vr::HmdMatrix34_t *transform)
            {
                return overlay->SetOverlayTransformAbsolute(handle, vr::TrackingUniverseStanding, transform);
            };

            set_native_visible = [overlay](vr::VROverlayHandle_t handle, bool visible)
            {
                return visible ? overlay->ShowOverlay(handle) : overlay->HideOverlay(handle);
            };

            submit_texture = [overlay](vr::VROverlayHandle_t handle, const vr::Texture_t *texture)
            {
                return overlay->SetOverlayTexture(handle, texture);
            };

            destroy_overlay = [overlay](vr::VROverlayHandle_t handle)
            {
                overlay->HideOverlay(handle);
                overlay->ClearOverlayTexture(handle);
                overlay->DestroyOverlay(handle);
            };

            release_texture = [overlay](vr::VROverlayHandle_t handle)
            {
                overlay->ClearOverlayTexture(handle);
                overlay->HideOverlay(handle);
            };
        }

        template <typename poll_type, typename acknowledge_type>
        static bool process_quit_event(poll_type poll, acknowledge_type acknowledge)
        {
            vr::VREvent_t event{};

            while(poll(event))
            {
                if(event.eventType == vr::VREvent_Quit)
                {
                    acknowledge();
                    return true;
                }
            }

            return false;
        }

        void initialize_surface(overlay_surface_t &surface, const string &key, const string &name, bool beam, bool backside = false)
        {
            if(surface.handle != vr::k_ulOverlayHandleInvalid)
            {
                return;
            }

            vr::VROverlayHandle_t handle = vr::k_ulOverlayHandleInvalid;

            try
            {
                CHECK_VR(create_overlay(key.c_str(), name.c_str(), &handle), beam ? CREATE_LASER_OPERATION : CREATE_WINDOW_OPERATION);
                CHECK_VR(set_input(handle), beam ? SET_LASER_INPUT_OPERATION : SET_WINDOW_INPUT_OPERATION);

                if(!beam)
                {
                    CHECK_VR(set_alpha(handle), SET_WINDOW_ALPHA_OPERATION);

                    if(backside)
                    {
                        const vr::VRTextureBounds_t BACK_TEXTURE_BOUNDS{1.0f, 0.0f, 0.0f, 1.0f};
                        CHECK_VR(set_texture_bounds(handle, &BACK_TEXTURE_BOUNDS), SET_BACK_TEXTURE_BOUNDS_OPERATION);
                        surface.texture_bounds = BACK_TEXTURE_BOUNDS;
                    }
                }

                surface.handle = handle;
            }
            catch(...)
            {
                if(handle != vr::k_ulOverlayHandleInvalid)
                {
                    destroy_overlay(handle);
                }

                throw;
            }
        }

        vr::EVROverlayError recover_surface_handle(overlay_surface_t &surface, vr::EVROverlayError result)
        {
            if((result == vr::VROverlayError_InvalidHandle) || (result == vr::VROverlayError_UnknownOverlay))
            {
                auto retry_delay = surface.retry_delay;
                surface = {};
                surface.retry_delay = retry_delay;
            }

            return result;
        }

        bool submit_surface(overlay_surface_t &surface, void *texture, uint64_t generation, bool force = false)
        {
            if((surface.generation == generation) && !force)
            {
                return false;
            }

            vr::Texture_t value{texture, vr::TextureType_DirectX, vr::ColorSpace_Gamma};
            CHECK_VR(recover_surface_handle(surface, submit_texture(surface.handle, &value)), SUBMIT_TEXTURE_OPERATION);

            if(flush_command_list)
            {
                flush_command_list();
            }

            surface.generation = generation;
            return true;
        }

        bool render_surface(overlay_surface_t &panel, uint64_t revision, const function<gpu_surface_t &()> &render)
        {
            if(panel.failed_revision && ((*panel.failed_revision) == revision))
            {
                return false;
            }

            gpu_surface_t *surface = nullptr;

            try
            {
                surface = &render();
            }
            catch(const graphics_error &error)
            {
                if(error.is_drawing_invalid())
                {
                    panel.failed_revision = revision;
                }

                throw;
            }
            catch(const bad_alloc &)
            {
                throw;
            }
            catch(...)
            {
                panel.failed_revision = revision;
                throw;
            }

            panel.failed_revision.reset();
            return submit_surface(panel, surface->texture.get(), surface->generation);
        }

        void defer_surface(overlay_surface_t &surface, chrono::steady_clock::time_point now = chrono::steady_clock::now())
        {
            surface.next_retry = now + surface.retry_delay;
            surface.retry_delay = min(surface.retry_delay * int32_t{2}, MAXIMUM_RETRY_DELAY);
        }

        bool update_beam(overlay_surface_t &beam, chrono::steady_clock::time_point now, const function<void()> &update, chrono::steady_clock::time_point (*get_retry_time)() = nullptr)
        {
            if(now < beam.next_retry)
            {
                return false;
            }

            try
            {
                update();
                beam.retry_delay = INITIAL_RETRY_DELAY;
                return true;
            }
            catch(const graphics_error &error)
            {
                if(error.requires_recovery())
                {
                    throw;
                }

                defer_surface(beam, get_retry_time ? get_retry_time() : now);
                (cerr << get_localized_error_message(error)) << '\n';
            }
            catch(const exception &error)
            {
                defer_surface(beam, get_retry_time ? get_retry_time() : now);
                (cerr << get_localized_error_message(error)) << '\n';
            }

            return false;
        }

        void update_panel(overlay_surface_t &panel, chrono::steady_clock::time_point now, const function<void()> &update_texture, const function<void()> &update_presentation)
        {
            exception_ptr texture_error;
            bool texture_updated = false;

            if(now >= panel.next_retry)
            {
                try
                {
                    update_texture();
                    texture_updated = true;
                }
                catch(const graphics_error &error)
                {
                    if(error.requires_recovery())
                    {
                        throw;
                    }

                    texture_error = current_exception();
                }
                catch(...)
                {
                    texture_error = current_exception();
                }
            }

            if(panel.handle != vr::k_ulOverlayHandleInvalid)
            {
                update_presentation();

                if(texture_updated)
                {
                    panel.retry_delay = INITIAL_RETRY_DELAY;
                }
            }

            if(texture_error)
            {
                rethrow_exception(texture_error);
            }
        }

        void destroy_window(window_surface_t &window)
        {
            for(auto *panel : {&window.front, &window.back})
            {
                if(panel->handle != vr::k_ulOverlayHandleInvalid)
                {
                    destroy_overlay(panel->handle);
                    *panel = {};
                }
            }

            for(auto &panel : window.back_segment_list)
            {
                if(panel.handle != vr::k_ulOverlayHandleInvalid)
                {
                    destroy_overlay(panel.handle);
                }
            }

            window.back_segment_list.clear();
        }

        void discard_missing_window_list(const service_frame_t &frame, const function<void(uint64_t)> &discard)
        {
            if(panel_map.empty())
            {
                return;
            }

            unordered_set<uint64_t> visible_window_id_set;
            visible_window_id_set.reserve(frame.window_list.size());

            for(const auto &entry : frame.window_list)
            {
                visible_window_id_set.insert(entry.surface->id);
            }

            vector<uint64_t> removed_window_id_list;

            for(const auto &[id, surface] : panel_map)
            {
                if(!visible_window_id_set.contains(id))
                {
                    removed_window_id_list.push_back(id);
                }
            }

            for(auto id : removed_window_id_list)
            {
                discard(id);
            }
        }

        void invalidate_surface(overlay_surface_t &surface)
        {
            if(surface.handle != vr::k_ulOverlayHandleInvalid)
            {
                release_texture(surface.handle);
            }

            surface.generation = 0u;
            surface.visible.reset();
            surface.next_retry = {};
            surface.retry_delay = INITIAL_RETRY_DELAY;
        }

        void invalidate_texture_list()
        {
            for(auto &[id, window] : panel_map)
            {
                invalidate_surface(window.front);
                invalidate_surface(window.back);

                for(auto &panel : window.back_segment_list)
                {
                    invalidate_surface(panel);
                }
            }

            for(auto &[hand, beam] : beam_map)
            {
                invalidate_surface(beam);
            }

            for(auto &[hand, dot] : dot_map)
            {
                invalidate_surface(dot);
            }

            invalidate_surface(world_marker);
            world_marker_texture.reset();
        }

        vr::EVROverlayError set_width(overlay_surface_t &surface, double width)
        {
            REQUIRE((isfinite(width) && (width > 0.0)) && (width <= static_cast<double>(numeric_limits<float>::max())), error_key_t::physical_scale_invalid);
            const float NATIVE_WIDTH = static_cast<float>(width);
            REQUIRE(NATIVE_WIDTH > 0.0f, error_key_t::physical_scale_invalid);

            if(surface.width && ((*surface.width) == NATIVE_WIDTH))
            {
                return vr::VROverlayError_None;
            }

            auto result = recover_surface_handle(surface, set_native_width(surface.handle, NATIVE_WIDTH));

            if(result == vr::VROverlayError_None)
            {
                surface.width = NATIVE_WIDTH;
            }
            else
            {
                surface.width.reset();
            }

            return result;
        }

        vr::EVROverlayError set_bounds(overlay_surface_t &surface, const vr::VRTextureBounds_t &bounds)
        {
            if(surface.texture_bounds && (((surface.texture_bounds->uMin == bounds.uMin) && (surface.texture_bounds->uMax == bounds.uMax)) && ((surface.texture_bounds->vMin == bounds.vMin) && (surface.texture_bounds->vMax == bounds.vMax))))
            {
                return vr::VROverlayError_None;
            }

            auto result = recover_surface_handle(surface, set_texture_bounds(surface.handle, &bounds));

            if(result == vr::VROverlayError_None)
            {
                surface.texture_bounds = bounds;
            }
            else
            {
                surface.texture_bounds.reset();
            }

            return result;
        }

        vr::EVROverlayError set_curvature(overlay_surface_t &surface, double curvature, double width)
        {
            double fraction = (curvature * width) / (2.0 * numbers::pi_v<double>);
            REQUIRE((isfinite(fraction) && (fraction >= 0.0)) && (fraction < 1.0), error_key_t::curvature_invalid);
            float native_curvature = static_cast<float>(fraction);

            if(native_curvature == 0.0f)
            {
                REQUIRE(!surface.curvature_may_be_applied, error_key_t::curvature_invalid);
                surface.curvature = 0.0f;
                return vr::VROverlayError_None;
            }

            if(surface.curvature && ((*surface.curvature) == native_curvature))
            {
                return vr::VROverlayError_None;
            }

            surface.curvature_may_be_applied = true;
            auto result = recover_surface_handle(surface, set_native_curvature(surface.handle, native_curvature));

            if(result == vr::VROverlayError_None)
            {
                surface.curvature = native_curvature;
            }
            else
            {
                surface.curvature.reset();
            }

            return result;
        }

        vr::EVROverlayError set_texel_aspect(overlay_surface_t &surface, float aspect)
        {
            if(surface.texel_aspect && ((*surface.texel_aspect) == aspect))
            {
                return vr::VROverlayError_None;
            }

            auto result = recover_surface_handle(surface, set_native_texel_aspect(surface.handle, aspect));

            if(result == vr::VROverlayError_None)
            {
                surface.texel_aspect = aspect;
            }
            else
            {
                surface.texel_aspect.reset();
            }

            return result;
        }

        vr::EVROverlayError set_transform(overlay_surface_t &surface, const vr::HmdMatrix34_t &transform)
        {
            if(surface.transform && is_same_transform(*surface.transform, transform))
            {
                return vr::VROverlayError_None;
            }

            auto result = recover_surface_handle(surface, set_native_transform(surface.handle, &transform));

            if(result == vr::VROverlayError_None)
            {
                surface.transform = transform;
            }
            else
            {
                surface.transform.reset();
            }

            return result;
        }

        vr::EVROverlayError set_sort_order(overlay_surface_t &surface, bool beam)
        {
            uint32_t order = beam ? LASER_SORT_ORDER : WINDOW_SORT_ORDER;

            if(surface.sort_order && ((*surface.sort_order) == order))
            {
                return vr::VROverlayError_None;
            }

            auto result = recover_surface_handle(surface, set_order(surface.handle, order));

            if(result == vr::VROverlayError_None)
            {
                surface.sort_order = order;
            }
            else
            {
                surface.sort_order.reset();
            }

            return result;
        }

        vr::EVROverlayError set_visible(overlay_surface_t &surface, bool visible)
        {
            if(surface.visible && ((*surface.visible) == visible))
            {
                return vr::VROverlayError_None;
            }

            auto result = recover_surface_handle(surface, set_native_visible(surface.handle, visible));

            if(result == vr::VROverlayError_None)
            {
                surface.visible = visible;
            }
            else
            {
                surface.visible.reset();
            }

            return result;
        }

        void update_window(window_surface_t &window, const string &key, const string &name, uint64_t revision, double width, const vr::HmdMatrix34_t &transform, const function<gpu_surface_t &()> &render, double curvature = 0.0)
        {
            window.submitted = false;
            curvature = get_effective_curvature(width, curvature);

            if((curvature == 0.0) && window.front.curvature_may_be_applied)
            {
                destroy_overlay(window.front.handle);
                window.front = {};
            }

            if(curvature == 0.0)
            {
                for(auto &panel : window.back_segment_list)
                {
                    if(panel.handle != vr::k_ulOverlayHandleInvalid)
                    {
                        destroy_overlay(panel.handle);
                    }
                }

                window.back_segment_list.clear();
            }
            else
            {
                if(window.back.handle != vr::k_ulOverlayHandleInvalid)
                {
                    destroy_overlay(window.back.handle);
                    window.back = {};
                }

                size_t count = get_curve_segment_count(width, curvature, MAXIMUM_BACK_SAG_ERROR_METERS, static_cast<size_t>(vr::k_unMaxOverlayCount - RESERVED_OVERLAY_COUNT), true);

                for(size_t index = count;index < window.back_segment_list.size();index++)
                {
                    auto &panel = window.back_segment_list[index];

                    if(panel.handle != vr::k_ulOverlayHandleInvalid)
                    {
                        destroy_overlay(panel.handle);
                    }
                }

                window.back_segment_list.resize(count);
            }

            gpu_surface_t *rendered_surface = nullptr;
            exception_ptr render_error;
            exception_ptr update_error;
            auto get_surface = [&]() -> gpu_surface_t &
            {
                if(render_error)
                {
                    rethrow_exception(render_error);
                }

                if(!rendered_surface)
                {
                    try
                    {
                        rendered_surface = &render();
                    }
                    catch(...)
                    {
                        render_error = current_exception();
                        throw;
                    }
                }

                return *rendered_surface;
            };

            for(bool backside : {false, true})
            {
                auto &panel = backside ? window.back : window.front;

                try
                {
                    if(backside && (curvature != 0.0))
                    {
                        continue;
                    }

                    bool submitted = false;

                    update_panel(panel, chrono::steady_clock::now(), [&]()
                    {
                        initialize_surface(panel, backside ? (key + BACK_OVERLAY_SUFFIX) : key, name, false, backside);
                        submitted = render_surface(panel, revision, get_surface);
                    },

                    [&]()
                    {
                        CHECK_VR(set_width(panel, width), SET_WINDOW_WIDTH_OPERATION);
                        CHECK_VR(set_curvature(panel, curvature, width), SET_WINDOW_CURVATURE_OPERATION);
                        CHECK_VR(set_transform(panel, backside ? get_back_transform(transform) : transform), MOVE_WINDOW_OPERATION);
                        CHECK_VR(set_sort_order(panel, false), SET_WINDOW_ORDER_OPERATION);
                        bool was_visible = panel.visible.value_or(false);
                        CHECK_VR(set_visible(panel, panel.generation != 0u), SHOW_WINDOW_OPERATION);

                        if((!was_visible && panel.visible.value_or(false)) && rendered_surface)
                        {
                            panel.generation = 0u;
                            submitted = submit_surface(panel, rendered_surface->texture.get(), rendered_surface->generation, true);
                        }

                        window.submitted = window.submitted || (submitted && panel.visible.value_or(false));
                    });
                }
                catch(const graphics_error &error)
                {
                    if(error.requires_recovery())
                    {
                        throw;
                    }

                    defer_surface(panel);

                    if(!update_error)
                    {
                        update_error = current_exception();
                    }
                }
                catch(...)
                {
                    defer_surface(panel);

                    if(!update_error)
                    {
                        update_error = current_exception();
                    }
                }
            }

            for(size_t index = 0u;index < window.back_segment_list.size();index++)
            {
                auto &panel = window.back_segment_list[index];

                try
                {
                    auto geometry = get_curve_back_segment(width, curvature, index, window.back_segment_list.size());
                    auto segment_transform = openvr_runtime::get_matrix(get_world_point(transform, geometry.position), get_world_vector(transform, geometry.x_axis), get_world_vector(transform, geometry.y_axis), get_world_vector(transform, geometry.z_axis));
                    vr::VRTextureBounds_t bounds{static_cast<float>(geometry.u_min), 0.0f, static_cast<float>(geometry.u_max), 1.0f};
                    bool submitted = false;

                    update_panel(panel, chrono::steady_clock::now(), [&]()
                    {
                        initialize_surface(panel, ((key + BACK_OVERLAY_SUFFIX) + ".") + to_string(index), name, false);
                        submitted = render_surface(panel, revision, get_surface);
                    },

                    [&]()
                    {
                        CHECK_VR(set_bounds(panel, bounds), SET_BACK_TEXTURE_BOUNDS_OPERATION);
                        CHECK_VR(set_width(panel, geometry.width), SET_WINDOW_WIDTH_OPERATION);
                        CHECK_VR(set_texel_aspect(panel, static_cast<float>(geometry.texel_aspect)), SET_BACK_TEXEL_ASPECT_OPERATION);
                        CHECK_VR(set_transform(panel, segment_transform), MOVE_WINDOW_OPERATION);
                        CHECK_VR(set_sort_order(panel, false), SET_WINDOW_ORDER_OPERATION);
                        bool was_visible = panel.visible.value_or(false);
                        CHECK_VR(set_visible(panel, panel.generation != 0u), SHOW_WINDOW_OPERATION);

                        if((!was_visible && panel.visible.value_or(false)) && rendered_surface)
                        {
                            panel.generation = 0u;
                            submitted = submit_surface(panel, rendered_surface->texture.get(), rendered_surface->generation, true);
                        }

                        window.submitted = window.submitted || (submitted && panel.visible.value_or(false));
                    });
                }
                catch(const graphics_error &error)
                {
                    if(error.requires_recovery())
                    {
                        throw;
                    }

                    defer_surface(panel);

                    if(!update_error)
                    {
                        update_error = current_exception();
                    }
                }
                catch(...)
                {
                    defer_surface(panel);

                    if(!update_error)
                    {
                        update_error = current_exception();
                    }
                }
            }

            if(update_error)
            {
                rethrow_exception(update_error);
            }
        }
};

overlay_manager::overlay_manager(openvr_runtime &vr, steamvr_input &input, graphics_renderer &graphics) : state(make_unique<implementation>(vr.get_overlay())), vr(vr), input(input), graphics(graphics), prefix(OVERLAY_PREFIX + to_string(get_current_process_id()))
{
    state->flush_command_list = [this]()
    {
        this->graphics.flush_command_list();
    };
}

overlay_manager::~overlay_manager()
{
    for(auto &[id, window] : state->panel_map)
    {
        if(!handles_abandoned)
        {
            state->destroy_window(window);
        }

        graphics.discard(id);
    }

    if(!handles_abandoned)
    {
        for(const auto &[hand, beam] : state->beam_map)
        {
            destroy(beam.handle);
        }

        for(const auto &[hand, dot] : state->dot_map)
        {
            destroy(dot.handle);
        }

        destroy(state->world_marker.handle);
    }
}

void overlay_manager::abandon_handles() noexcept
{
    handles_abandoned = true;
}

void overlay_manager::invalidate_texture_list()
{
    state->invalidate_texture_list();
    beam_texture.reset();
    dot_texture.reset();
}

void overlay_manager::destroy(vr::VROverlayHandle_t handle) noexcept
{
    if(handle != vr::k_ulOverlayHandleInvalid)
    {
        vr.get_overlay()->HideOverlay(handle);
        vr.get_overlay()->ClearOverlayTexture(handle);
        vr.get_overlay()->DestroyOverlay(handle);
    }
}

void overlay_manager::discard(uint64_t window)
{
    auto found = state->panel_map.find(window);

    if(found != state->panel_map.end())
    {
        state->destroy_window(found->second);
        state->panel_map.erase(found);
    }

    graphics.discard(window);
}

size_t overlay_manager::get_count() const
{
    return state->panel_map.size();
}

void overlay_manager::create_beam_texture()
{
    if(!beam_texture)
    {
        vector<uint8_t> pixel_data((BEAM_TEXTURE_WIDTH * BEAM_TEXTURE_HEIGHT) * TEXTURE_PIXEL_BYTE_COUNT);
        double center = (static_cast<double>(BEAM_TEXTURE_HEIGHT) - 1.0) * 0.5;
        double half_height = static_cast<double>(BEAM_TEXTURE_HEIGHT) * 0.5;
        size_t center_row = BEAM_TEXTURE_HEIGHT / size_t{2u};

        for(size_t y = 0u;y < BEAM_TEXTURE_HEIGHT;y++)
        {
            double glow = max(0.0, 1.0 - (abs(static_cast<double>(y) - center) / half_height));
            bool core = (y >= (center_row - BEAM_CORE_HALF_HEIGHT)) && (y <= (center_row + BEAM_CORE_HALF_HEIGHT));
            uint8_t alpha = core ? COLOR_CHANNEL_MAXIMUM : static_cast<uint8_t>((static_cast<double>(BEAM_EDGE_ALPHA) * glow) * glow);

            for(size_t x = 0u;x < BEAM_TEXTURE_WIDTH;x++)
            {
                size_t index = ((y * BEAM_TEXTURE_WIDTH) + x) * TEXTURE_PIXEL_BYTE_COUNT;
                pixel_data[index] = COLOR_CHANNEL_MAXIMUM;
                pixel_data[index + GREEN_CHANNEL_OFFSET] = core ? BEAM_CORE_GREEN : BEAM_EDGE_GREEN;
                pixel_data[index + RED_CHANNEL_OFFSET] = core ? BEAM_CORE_BLUE : BEAM_EDGE_BLUE;
                pixel_data[index + ALPHA_CHANNEL_OFFSET] = alpha;
            }
        }

        beam_texture = graphics.create_texture(BEAM_TEXTURE_WIDTH, BEAM_TEXTURE_HEIGHT, pixel_data);
    }
}

void overlay_manager::get_tracking(service_runtime &runtime)
{
    auto sampled = chrono::steady_clock::now();
    array<vr::TrackedDevicePose_t, vr::k_unMaxTrackedDeviceCount> pose_list{};
    vr.get_system()->GetDeviceToAbsoluteTrackingPose(vr::TrackingUniverseStanding, TRACKING_PREDICTION_SECOND, pose_list.data(), static_cast<uint32_t>(pose_list.size()));
    runtime.update_head_pose(openvr_runtime::create_from_tracking(pose_list[vr::k_unTrackedDeviceIndex_Hmd]));
    runtime.initialize_world_origin();
    const array HAND_LIST{LEFT_HAND, RIGHT_HAND};
    array<vr::TrackedDeviceIndex_t, HAND_LIST.size()> device_list{};

    for(size_t index = 0u;index < HAND_LIST.size();index++)
    {
        const auto &hand = HAND_LIST[index];
        auto role = (hand == LEFT_HAND) ? vr::TrackedControllerRole_LeftHand : vr::TrackedControllerRole_RightHand;
        auto device = vr.get_system()->GetTrackedDeviceIndexForControllerRole(role);
        device_list[index] = device;
        runtime.frame_map[hand] = (static_cast<size_t>(device) < pose_list.size()) ? openvr_runtime::create_from_tracking(pose_list[device]) : nullopt;
    }

    runtime.publish_tracking();
    quat_t laser_rotation = quat_t::create_from_euler(runtime.laser_rotation_offset);
    array<optional<pose_t>, HAND_LIST.size()> pointer_pose_list;
    array<bool, HAND_LIST.size()> interacting{};
    input.update(state->interaction_state.front(), state->interaction_state.back());

    for(size_t index = 0u;index < HAND_LIST.size();index++)
    {
        const auto &hand = HAND_LIST[index];
        const auto &transform = runtime.frame_map.at(hand);
        auto tip = input.get_pointer_pose(hand, TRACKING_PREDICTION_SECOND);

        if(!tip && transform)
        {
            tip = input.get_render_model_tip(hand, *vr.get_system(), device_list[index], *transform);
        }

        if(!transform && !tip)
        {
            state->pointer_pose_map.erase(hand);
            runtime.handle_pointer_lost(hand);
            continue;
        }

        pose_t fallback;

        if(transform)
        {
            fallback.rotation = (transform->rotation * state->POINTER_PITCH_ROTATION) * laser_rotation;
            vec3_t fallback_direction = fallback.rotation.rotate(vec3_t{0.0, 0.0, -1.0});
            double side = (hand == LEFT_HAND) ? -POINTER_SIDE_OFFSET : POINTER_SIDE_OFFSET;
            fallback.position = (transform->position + (fallback_direction * POINTER_FORWARD_OFFSET)) + transform->rotation.rotate(vec3_t{side, POINTER_VERTICAL_OFFSET, 0.0} + runtime.laser_position_offset);
        }

        const auto &pointer_pose = pointer_pose_list[index].emplace(steamvr_input::resolve_pointer_pose(state->pointer_pose_map[hand], tip, fallback, sampled));
        interacting[index] = runtime.is_pointer_interacting(hand, pointer_pose.position, pointer_pose.rotation.rotate(vec3_t{0.0, 0.0, -1.0}));
    }

    if(interacting != state->interaction_state)
    {
        input.update(interacting.front(), interacting.back());
        state->interaction_state = interacting;
    }

    for(size_t index = 0u;index < HAND_LIST.size();index++)
    {
        const auto &hand = HAND_LIST[index];
        auto controller = input.get_controller_input(hand);
        runtime.update_global_pointer(hand, controller);

        if(const auto &pose = pointer_pose_list[index])
        {
            runtime.update_pointer(hand, pose->position, pose->rotation.rotate(vec3_t{0.0, 0.0, -1.0}), controller, pose->rotation, sampled);
        }
    }
}

void overlay_manager::discard_missing_window_list(const service_frame_t &frame)
{
    state->discard_missing_window_list(frame, [this](uint64_t id)
    {
        discard(id);
    });
}

void overlay_manager::render_window_list(service_runtime &runtime, const service_frame_t &frame)
{
    for(const auto &entry : frame.window_list)
    {
        const auto &item = entry.surface;
        uint64_t id = item->id;
        const auto &transform = entry.transform;
        auto &window = state->panel_map[id];
        window.submitted = false;

        try
        {
            if(window.key.empty())
            {
                window.key = (prefix + WINDOW_OVERLAY_SEGMENT) + to_string(id);
                window.name = convert_u32str_to_str(item->name);
            }

            state->update_window(window, window.key, window.name, item->revision, entry.physical_width, openvr_runtime::get_matrix(transform), [&]() -> gpu_surface_t &
            {
                try
                {
                    return graphics.get_surface(*item);
                }
                catch(...)
                {
                    graphics.check_device();
                    throw;
                }
            },
            item->curvature);
        }
        catch(const graphics_error &error)
        {
            if(error.requires_recovery())
            {
                throw;
            }

            runtime.report_render_error(*item, error);
        }
        catch(const exception &error)
        {
            runtime.report_render_error(*item, error);
        }

        if(window.submitted)
        {
            graphics.record_window_submission(id);
        }
    }
}

void overlay_manager::render_beam(const u32string &hand, const service_frame_t &frame)
{
    auto &beam = state->beam_map.at(hand);
    auto found = frame.pointer_map.find(hand);

    if(found == frame.pointer_map.end())
    {
        if(beam.handle != vr::k_ulOverlayHandleInvalid)
        {
            CHECK_VR(state->set_visible(beam, false), HIDE_LASER_OPERATION);
        }

        return;
    }

    auto geometry = implementation::get_beam_geometry(frame.head, found->second);

    if(!geometry)
    {
        if(beam.handle != vr::k_ulOverlayHandleInvalid)
        {
            CHECK_VR(state->set_visible(beam, false), HIDE_LASER_OPERATION);
        }

        return;
    }

    create_beam_texture();

    if(beam.handle == vr::k_ulOverlayHandleInvalid)
    {
        string hand_name = convert_u32str_to_str(hand);
        state->initialize_surface(beam, (prefix + LASER_OVERLAY_SEGMENT) + hand_name, LASER_OVERLAY_TITLE, true);
    }

    CHECK_VR(state->set_sort_order(beam, true), SET_LASER_ORDER_OPERATION);
    state->submit_surface(beam, beam_texture.get(), graphics.get_device_generation());
    CHECK_VR(state->set_width(beam, geometry->length), SET_LASER_LENGTH_OPERATION);
    CHECK_VR(state->set_texel_aspect(beam, geometry->aspect), SET_LASER_THICKNESS_OPERATION);
    CHECK_VR(state->set_transform(beam, geometry->transform), MOVE_LASER_OPERATION);
    CHECK_VR(state->set_visible(beam, true), SHOW_LASER_OPERATION);
}

void overlay_manager::render_beam_list(const service_frame_t &frame)
{
    for(const u32string &hand : {LEFT_HAND, RIGHT_HAND})
    {
        auto &beam = state->beam_map[hand];

        state->update_beam(beam, chrono::steady_clock::now(), [&]()
        {
            try
            {
                render_beam(hand, frame);
            }
            catch(...)
            {
                graphics.check_device();
                throw;
            }
        },
        chrono::steady_clock::now);
        auto &dot = state->dot_map[hand];

        state->update_beam(dot, chrono::steady_clock::now(), [&]()
        {
            try
            {
                render_dot(hand, frame);
            }
            catch(...)
            {
                graphics.check_device();
                throw;
            }
        },
        chrono::steady_clock::now);
    }
}

void overlay_manager::render_dot(const u32string &hand, const service_frame_t &frame)
{
    auto &dot = state->dot_map.at(hand);
    auto pointer = frame.pointer_map.find(hand);
    auto geometry = (pointer == frame.pointer_map.end()) ? nullopt : implementation::get_dot_geometry(frame, pointer->second);

    if(!geometry)
    {
        if(dot.handle != vr::k_ulOverlayHandleInvalid)
        {
            CHECK_VR(state->set_visible(dot, false), HIDE_LASER_OPERATION);
        }

        return;
    }

    if(!dot_texture)
    {
        dot_texture = graphics.create_texture(DOT_TEXTURE_EDGE, DOT_TEXTURE_EDGE, implementation::create_dot_pixel_list());
    }

    if(dot.handle == vr::k_ulOverlayHandleInvalid)
    {
        state->initialize_surface(dot, (prefix + DOT_OVERLAY_SEGMENT) + convert_u32str_to_str(hand), DOT_OVERLAY_TITLE, true);
    }

    CHECK_VR(state->set_sort_order(dot, true), SET_LASER_ORDER_OPERATION);
    state->submit_surface(dot, dot_texture.get(), graphics.get_device_generation());
    CHECK_VR(state->set_width(dot, geometry->width), SET_LASER_LENGTH_OPERATION);
    CHECK_VR(state->set_transform(dot, geometry->transform), MOVE_LASER_OPERATION);
    CHECK_VR(state->set_visible(dot, true), SHOW_LASER_OPERATION);
}

void overlay_manager::render_world_origin_marker(const service_frame_t &frame)
{
    auto &marker = state->world_marker;
    auto pose = implementation::get_world_marker_pose(frame);

    if(!pose)
    {
        if(marker.handle != vr::k_ulOverlayHandleInvalid)
        {
            CHECK_VR(state->set_visible(marker, false), "IVROverlay::HideOverlay(World origin)");
        }

        return;
    }

    if(!state->world_marker_texture)
    {
        state->world_marker_texture = graphics.create_texture(implementation::WORLD_MARKER_EDGE, implementation::WORLD_MARKER_EDGE, implementation::create_world_marker_pixel_list());
    }

    state->initialize_surface(marker, prefix + ".world_origin", "EasyVRUI World origin", true);
    CHECK_VR(state->set_sort_order(marker, true), "IVROverlay::SetOverlaySortOrder(World origin)");
    state->submit_surface(marker, state->world_marker_texture.get(), graphics.get_device_generation());
    CHECK_VR(state->set_width(marker, implementation::WORLD_MARKER_WIDTH), "IVROverlay::SetOverlayWidthInMeters(World origin)");
    CHECK_VR(state->set_transform(marker, openvr_runtime::get_matrix(*pose)), "IVROverlay::SetOverlayTransformAbsolute(World origin)");
    CHECK_VR(state->set_visible(marker, true), "IVROverlay::ShowOverlay(World origin)");
}

bool overlay_manager::process_quit_event()
{
    auto system = vr.get_system();

    return implementation::process_quit_event([system](vr::VREvent_t &event)
    {
        return system->PollNextEvent(&event, sizeof(event));
    },

    [system]()
    {
        system->AcknowledgeQuit_Exiting();
    });
}

void overlay_manager::update_input_priority()
{
    input.update(state->interaction_state.front(), state->interaction_state.back());
}

bool overlay_manager::update_tracking(service_runtime &runtime)
{
    if(process_quit_event())
    {
        return false;
    }

    get_tracking(runtime);
    return true;
}

void overlay_manager::render(service_runtime &runtime, const service_frame_t &frame)
{
    try
    {
        discard_missing_window_list(frame);

        if((chrono::steady_clock::now() >= state->next_render_retry) && graphics.prepare_frame(&frame))
        {
            if(state->graphics_generation != graphics.get_device_generation())
            {
                invalidate_texture_list();
                state->graphics_generation = graphics.get_device_generation();
            }

            render_window_list(runtime, frame);
            render_beam_list(frame);
            render_world_origin_marker(frame);
        }
    }
    catch(const graphics_error &error)
    {
        if(error.requires_recovery())
        {
            invalidate_texture_list();
        }

        state->next_render_retry = chrono::steady_clock::now() + implementation::INITIAL_RETRY_DELAY;
        (cerr << get_localized_error_message(error)) << '\n';
    }
    catch(const exception &error)
    {
        state->next_render_retry = chrono::steady_clock::now() + implementation::INITIAL_RETRY_DELAY;
        (cerr << get_localized_error_message(error)) << '\n';
    }
}