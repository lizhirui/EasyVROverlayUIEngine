#include "overlay_manager.h"
#include "driver/graphics/graphics_error.h"
#include "localization/error_language.h"
#include "common/text_encoding.h"
#include "check_vr.h"
#include "driver/process/application_environment.h"
#include <json.hpp>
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

        struct beam_geometry_t
        {
            vr::HmdMatrix34_t transform;
            float length;
            float aspect;
        };

        vr::IVROverlay *overlay;
        function<vr::EVROverlayError(const char *, const char *, vr::VROverlayHandle_t *)> create_overlay;
        function<vr::EVROverlayError(vr::VROverlayHandle_t)> set_input;
        function<vr::EVROverlayError(vr::VROverlayHandle_t)> set_alpha;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, const vr::VRTextureBounds_t *)> set_texture_bounds;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, uint32_t)> set_order;
        function<vr::EVROverlayError(vr::VROverlayHandle_t, float)> set_native_width;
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

        static optional<beam_geometry_t> get_beam_geometry(const optional<pose_t> &head, const surface_pointer_t &pointer)
        {
            if(!head || (!pointer.hover && !pointer.capture))
            {
                return {};
            }

            const auto &target = (pointer.capture && (!pointer.hover || (pointer.hover->window != pointer.capture->window))) ? pointer.capture : pointer.hover;
            double end_distance = max(BEAM_ORIGIN_OFFSET, target->distance - BEAM_TARGET_OFFSET);
            double length = end_distance - BEAM_ORIGIN_OFFSET;

            if(length < MINIMUM_BEAM_LENGTH)
            {
                return {};
            }

            REQUIRE(isfinite(length) && (length <= static_cast<double>(numeric_limits<float>::max())), error_key_t::finite_number_required, "beam length");
            vec3_t start = pointer.origin + (pointer.direction * BEAM_ORIGIN_OFFSET);
            vec3_t end = pointer.origin + (pointer.direction * end_distance);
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
            optional<float> texel_aspect;
            optional<vr::HmdMatrix34_t> transform;
            optional<uint32_t> sort_order;
            optional<bool> visible;
            optional<uint64_t> failed_revision;
            chrono::steady_clock::time_point next_retry{};
            chrono::milliseconds retry_delay = INITIAL_RETRY_DELAY;
        };

        struct window_surface_t
        {
            overlay_surface_t front;
            overlay_surface_t back;
        };

        chrono::steady_clock::time_point next_render_retry{};
        uint64_t graphics_generation = 0u;
        unordered_map<uint64_t, window_surface_t> panel_map;
        unordered_map<u32string, overlay_surface_t> beam_map;
        const quat_t POINTER_PITCH_ROTATION = quat_t::create_from_euler(vec3_t{POINTER_PITCH_DEGREE, 0.0, 0.0});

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
                overlay->ClearOverlayTexture(handle);
                overlay->DestroyOverlay(handle);
            };

            release_texture = [overlay](vr::VROverlayHandle_t handle)
            {
                overlay->ClearOverlayTexture(handle);
                overlay->HideOverlay(handle);
            };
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

        void submit_surface(overlay_surface_t &surface, void *texture, uint64_t generation, bool force = false)
        {
            if((surface.generation == generation) && !force)
            {
                return;
            }

            vr::Texture_t value{texture, vr::TextureType_DirectX, vr::ColorSpace_Gamma};
            CHECK_VR(submit_texture(surface.handle, &value), SUBMIT_TEXTURE_OPERATION);

            if(flush_command_list)
            {
                flush_command_list();
            }

            surface.generation = generation;
        }

        void render_surface(overlay_surface_t &panel, uint64_t revision, const function<gpu_surface_t &()> &render)
        {
            if(panel.failed_revision && ((*panel.failed_revision) == revision))
            {
                return;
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
            submit_surface(panel, surface->texture.get(), surface->generation);
        }

        void defer_surface(overlay_surface_t &surface, chrono::steady_clock::time_point now = chrono::steady_clock::now())
        {
            surface.next_retry = now + surface.retry_delay;
            surface.retry_delay = min(surface.retry_delay * int32_t{2}, MAXIMUM_RETRY_DELAY);
        }

        bool update_beam(overlay_surface_t &beam, chrono::steady_clock::time_point now, const function<void()> &update)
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

                defer_surface(beam, now);
                (cerr << get_localized_error_message(error)) << '\n';
            }
            catch(const exception &error)
            {
                defer_surface(beam, now);
                (cerr << get_localized_error_message(error)) << '\n';
            }

            return false;
        }

        void update_panel(overlay_surface_t &panel, chrono::steady_clock::time_point now, const function<void()> &update_texture, const function<void()> &update_presentation)
        {
            exception_ptr texture_error;

            if(now >= panel.next_retry)
            {
                try
                {
                    update_texture();
                    panel.retry_delay = INITIAL_RETRY_DELAY;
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
            }

            for(auto &[hand, beam] : beam_map)
            {
                invalidate_surface(beam);
            }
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

            auto result = set_native_width(surface.handle, NATIVE_WIDTH);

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

        vr::EVROverlayError set_texel_aspect(overlay_surface_t &surface, float aspect)
        {
            if(surface.texel_aspect && ((*surface.texel_aspect) == aspect))
            {
                return vr::VROverlayError_None;
            }

            auto result = overlay->SetOverlayTexelAspect(surface.handle, aspect);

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

            auto result = set_native_transform(surface.handle, &transform);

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

            auto result = set_order(surface.handle, order);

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

            auto result = set_native_visible(surface.handle, visible);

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

        void update_window(window_surface_t &window, const string &key, const string &name, uint64_t revision, double width, const vr::HmdMatrix34_t &transform, const function<gpu_surface_t &()> &render)
        {
            gpu_surface_t *rendered_surface = nullptr;
            exception_ptr render_error;
            exception_ptr update_error;
            auto now = chrono::steady_clock::now();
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
                    update_panel(panel, now, [&]()
                    {
                        initialize_surface(panel, backside ? (key + BACK_OVERLAY_SUFFIX) : key, name, false, backside);
                        render_surface(panel, revision, get_surface);
                    },

                    [&]()
                    {
                        CHECK_VR(set_width(panel, width), SET_WINDOW_WIDTH_OPERATION);
                        CHECK_VR(set_transform(panel, backside ? get_back_transform(transform) : transform), MOVE_WINDOW_OPERATION);
                        CHECK_VR(set_sort_order(panel, false), SET_WINDOW_ORDER_OPERATION);
                        bool was_visible = panel.visible.value_or(false);
                        CHECK_VR(set_visible(panel, panel.generation != 0u), SHOW_WINDOW_OPERATION);

                        if((!was_visible && panel.visible.value_or(false)) && rendered_surface)
                        {
                            submit_surface(panel, rendered_surface->texture.get(), rendered_surface->generation, true);
                        }
                    });
                }
                catch(const graphics_error &error)
                {
                    if(error.requires_recovery())
                    {
                        throw;
                    }

                    defer_surface(panel, now);

                    if(!update_error)
                    {
                        update_error = current_exception();
                    }
                }
                catch(...)
                {
                    defer_surface(panel, now);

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
        state->destroy_window(window);
    }

    for(const auto &[hand, beam] : state->beam_map)
    {
        destroy(beam.handle);
    }
}

void overlay_manager::invalidate_texture_list()
{
    state->invalidate_texture_list();
    beam_texture.reset();
}

void overlay_manager::destroy(vr::VROverlayHandle_t handle) noexcept
{
    if(handle != vr::k_ulOverlayHandleInvalid)
    {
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
    array<vr::TrackedDevicePose_t, vr::k_unMaxTrackedDeviceCount> pose_list;
    vr.get_system()->GetDeviceToAbsoluteTrackingPose(vr::TrackingUniverseStanding, TRACKING_PREDICTION_SECOND, pose_list.data(), static_cast<uint32_t>(pose_list.size()));
    runtime.update_head_pose(openvr_runtime::create_from_tracking(pose_list[vr::k_unTrackedDeviceIndex_Hmd]));

    if(!runtime.calibrated && runtime.frame_map[HEAD_FRAME])
    {
        auto head = runtime.frame_map[HEAD_FRAME]->position;
        runtime.world_origin = pose_t{vec3_t{head.x, head.y, head.z - INITIAL_WINDOW_DISTANCE}, quat_t{}};
        runtime.calibrated = true;
    }

    for(const u32string &hand : {LEFT_HAND, RIGHT_HAND})
    {
        auto role = (hand == LEFT_HAND) ? vr::TrackedControllerRole_LeftHand : vr::TrackedControllerRole_RightHand;
        auto index = vr.get_system()->GetTrackedDeviceIndexForControllerRole(role);
        runtime.frame_map[hand] = (static_cast<size_t>(index) < pose_list.size()) ? openvr_runtime::create_from_tracking(pose_list[index]) : nullopt;
    }

    runtime.publish_tracking();
    quat_t laser_rotation = quat_t::create_from_euler(runtime.laser_rotation_offset);

    for(const u32string &hand : {LEFT_HAND, RIGHT_HAND})
    {
        const auto &transform = runtime.frame_map.at(hand);

        if(!transform)
        {
            runtime.handle_pointer_lost(hand);
            continue;
        }

        quat_t rotation = (transform->rotation * state->POINTER_PITCH_ROTATION) * laser_rotation;
        vec3_t direction = rotation.rotate(vec3_t{0.0, 0.0, -1.0});
        double side = (hand == LEFT_HAND) ? -POINTER_SIDE_OFFSET : POINTER_SIDE_OFFSET;
        vec3_t origin = (transform->position + (direction * POINTER_FORWARD_OFFSET)) + transform->rotation.rotate(vec3_t{side, POINTER_VERTICAL_OFFSET, 0.0} + runtime.laser_position_offset);
        auto controller = input.get_controller_input(hand);
        runtime.update_pointer(hand, origin, direction, controller, rotation);
    }
}

void overlay_manager::render_window_list(service_runtime &runtime, const service_frame_t &frame)
{
    unordered_set<uint64_t> visible_window_id_set;

    for(const auto &entry : frame.window_list)
    {
        visible_window_id_set.insert(entry.surface->id);
    }

    vector<uint64_t> removed_window_id_list;

    for(const auto &[id, surface] : state->panel_map)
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

    for(const auto &entry : frame.window_list)
    {
        const auto &item = entry.surface;
        uint64_t id = item->id;
        const auto &transform = entry.transform;

        try
        {
            auto &window = state->panel_map[id];
            state->update_window(window, (prefix + WINDOW_OVERLAY_SEGMENT) + to_string(id), convert_u32str_to_str(item->name), item->revision, item->physical_scale, openvr_runtime::get_matrix(transform), [&]() -> gpu_surface_t &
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
            });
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
    }
}

void overlay_manager::render_beam(const u32string &hand, const service_frame_t &frame)
{
    auto &beam = state->beam_map.at(hand);
    create_beam_texture();
    string hand_name = convert_u32str_to_str(hand);
    state->initialize_surface(beam, (prefix + LASER_OVERLAY_SEGMENT) + hand_name, LASER_OVERLAY_TITLE, true);
    CHECK_VR(state->set_sort_order(beam, true), SET_LASER_ORDER_OPERATION);
    state->submit_surface(beam, beam_texture.get(), graphics.get_device_generation());
    auto found = frame.pointer_map.find(hand);

    if(found == frame.pointer_map.end())
    {
        CHECK_VR(state->set_visible(beam, false), HIDE_LASER_OPERATION);
        return;
    }

    auto geometry = implementation::get_beam_geometry(frame.head, found->second);

    if(!geometry)
    {
        CHECK_VR(state->set_visible(beam, false), HIDE_LASER_OPERATION);
        return;
    }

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
        });
    }
}

bool overlay_manager::update_tracking(service_runtime &runtime)
{
    input.update();
    vr::VREvent_t event{};

    while(vr.get_system()->PollNextEvent(&event, sizeof(event)))
    {
        if(event.eventType == vr::VREvent_Quit)
        {
            vr.get_system()->AcknowledgeQuit_Exiting();
            return false;
        }
    }

    get_tracking(runtime);
    return true;
}

void overlay_manager::render(service_runtime &runtime, const service_frame_t &frame)
{
    if(chrono::steady_clock::now() < state->next_render_retry)
    {
        return;
    }

    try
    {
        if(!graphics.prepare_frame())
        {
            return;
        }

        if(state->graphics_generation != graphics.get_device_generation())
        {
            invalidate_texture_list();
            state->graphics_generation = graphics.get_device_generation();
        }

        render_window_list(runtime, frame);
        render_beam_list(frame);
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