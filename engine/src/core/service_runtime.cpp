#include "service_runtime.h"
#include "driver/keyboard/desktop_keyboard_input.h"
#include "core/input_router.h"
#include "geometry/curve_segment.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "localization/error_language.h"
#include "render/drawing_reader.h"
#include "serialization/geometry_encode.h"
#include "serialization/error_encode.h"
#include <json.hpp>
#include <magic_enum/magic_enum.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <unordered_set>
#include <vector>
#include <unordered_map>

using namespace std;

uint64_t service_runtime::find_surface(uint64_t session, uint64_t local_id) const
{
    auto client = session_map.find(session);
    REQUIRE(client != session_map.end(), error_key_t::unknown_object);
    auto found = client->second.find(local_id);
    REQUIRE(found != client->second.end(), error_key_t::unknown_object);
    return found->second;
}

void service_runtime::record_closed_window(uint64_t session, uint64_t id)
{
    auto &range_map = closed_range_map[session];
    auto next = range_map.upper_bound(id);
    uint64_t start = id;
    uint64_t end = id;

    if(next != range_map.begin())
    {
        auto previous = prev(next);

        if(previous->second >= id)
        {
            return;
        }

        if((id - previous->second) == uint64_t{1u})
        {
            start = previous->first;
            range_map.erase(previous);
        }
    }

    if((next != range_map.end()) && ((next->first - id) == uint64_t{1u}))
    {
        end = next->second;
        range_map.erase(next);
    }

    range_map.emplace(start, end);
}

bool service_runtime::is_closed_window(uint64_t session, uint64_t id) const
{
    auto found = closed_range_map.find(session);

    if(found == closed_range_map.end())
    {
        return false;
    }

    auto next = found->second.upper_bound(id);
    return (next != found->second.begin()) && (prev(next)->second >= id);
}

double service_runtime::get_physical_width(const window_surface_t &surface) const
{
    if(surface.auxiliary)
    {
        auto owner = get_surface_by_id(input->get_current_window_id());

        if(owner)
        {
            return (static_cast<double>(surface.width) / LOGICAL_PIXELS_PER_METER) * owner->physical_scale;
        }
    }

    return (static_cast<double>(surface.width) / LOGICAL_PIXELS_PER_METER) * surface.physical_scale;
}

vec3_t service_runtime::get_surface_local_point(const window_surface_t &surface, double physical_width, double left, double top) const
{
    double horizontal = ((left / static_cast<double>(surface.width)) - 0.5) * physical_width;
    double vertical = ((static_cast<double>(surface.height) * 0.5) - top) * (physical_width / static_cast<double>(surface.width));
    double curvature = get_effective_curvature(physical_width, surface.curvature);

    if(curvature == 0.0)
    {
        return vec3_t{horizontal, vertical, 0.0};
    }

    double angle = curvature * horizontal;
    double half_sine = sin(angle * 0.5);
    return vec3_t{sin(angle) / curvature, vertical, ((2.0 * half_sine) * half_sine) / curvature};
}

optional<pose_t> service_runtime::resolve_pose(const window_surface_t &surface, unordered_map<uint64_t, optional<pose_t>> &pose_cache) const
{
    if(auto cached = pose_cache.find(surface.id); cached != pose_cache.end())
    {
        return cached->second;
    }

    optional<pose_t> anchor;

    if(surface.auxiliary)
    {
        anchor = input->get_reference_pose(surface);
    }
    else
    {
        switch(surface.reference)
        {
            case reference_type_key_t::world:
            {
                anchor = world_origin;
                break;
            }

            case reference_type_key_t::body:
            {
                anchor = get_body_pose();
                break;
            }

            case reference_type_key_t::head:
            {
                auto frame = frame_map.find(HEAD_REFERENCE);

                if(frame != frame_map.end())
                {
                    anchor = frame->second;
                }

                break;
            }

            case reference_type_key_t::left:
            {
                auto frame = frame_map.find(LEFT_REFERENCE);

                if(frame != frame_map.end())
                {
                    anchor = frame->second;
                }

                break;
            }

            case reference_type_key_t::right:
            {
                auto frame = frame_map.find(RIGHT_REFERENCE);

                if(frame != frame_map.end())
                {
                    anchor = frame->second;
                }

                break;
            }
        }
    }

    if(anchor)
    {
        anchor = (*anchor) * pose_t{surface.position, quat_t::create_from_euler(surface.rotation)};

        if(!anchor->is_finite())
        {
            anchor.reset();
        }
    }

    pose_cache.insert_or_assign(surface.id, anchor);
    return anchor;
}

optional<pose_t> service_runtime::get_center_pose(const window_surface_t &surface, unordered_map<uint64_t, optional<pose_t>> &pose_cache) const
{
    auto anchor = resolve_pose(surface, pose_cache);

    if(!anchor)
    {
        return nullopt;
    }

    double physical_width = get_physical_width(surface);
    double height = (static_cast<double>(surface.height) / static_cast<double>(surface.width)) * physical_width;
    pose_t center = (*anchor) * pose_t{vec3_t{physical_width * 0.5, -height * 0.5, 0.0}, quat_t{}};
    return center.is_finite() ? optional<pose_t>{center} : nullopt;
}

bool service_runtime::is_eligible(const window_surface_t &surface, const u32string &hand, unordered_map<uint64_t, bool> &eligibility_cache) const
{
    if(auto cached = eligibility_cache.find(surface.id); cached != eligibility_cache.end())
    {
        return cached->second;
    }

    const window_surface_t *target = &surface;

    if(surface.auxiliary)
    {
        auto owner = get_surface_by_id(get_current_window_id());

        if(!input->is_input_ui_surface_active(surface) || (!owner || owner->auxiliary))
        {
            eligibility_cache.insert_or_assign(surface.id, false);
            return false;
        }

        target = owner.get();
    }

    bool eligible = false;

    if(target->reference == reference_type_key_t::left)
    {
        eligible = hand == RIGHT_REFERENCE;
    }
    else if(target->reference == reference_type_key_t::right)
    {
        eligible = hand == LEFT_REFERENCE;
    }
    else
    {
        eligible = ((target->reference == reference_type_key_t::world) || (target->reference == reference_type_key_t::body)) || (target->reference == reference_type_key_t::head);
    }

    eligibility_cache.insert_or_assign(surface.id, eligible);
    return eligible;
}

optional<surface_hit_t> service_runtime::intersect(const window_surface_t &surface, vec3_t origin, vec3_t direction, bool outside, unordered_map<uint64_t, optional<pose_t>> &pose_cache) const
{
    auto transform = get_center_pose(surface, pose_cache);

    if(!transform)
    {
        return nullopt;
    }

    pose_t inverse = transform->get_inverse();
    vec3_t local_origin = inverse.transform_point(origin);
    vec3_t local_direction = inverse.rotation.rotate(direction);
    double physical_width = get_physical_width(surface);
    double curvature = get_effective_curvature(physical_width, surface.curvature);
    array<double, 2u> distance_list{};

    if(curvature == 0.0)
    {
        if(local_direction.z == 0.0)
        {
            return nullopt;
        }

        distance_list[0u] = -local_origin.z / local_direction.z;
        distance_list[1u] = distance_list[0u];
    }
    else
    {
        double a = curvature * ((local_direction.x * local_direction.x) + (local_direction.z * local_direction.z));
        double b = 2.0 * ((curvature * ((local_origin.x * local_direction.x) + (local_origin.z * local_direction.z))) - local_direction.z);
        double c = (curvature * ((local_origin.x * local_origin.x) + (local_origin.z * local_origin.z))) - (2.0 * local_origin.z);
        double discriminant = (b * b) - ((4.0 * a) * c);

        if((a == 0.0) || (discriminant < 0.0))
        {
            return nullopt;
        }

        double root = sqrt(discriminant);
        double q = -0.5 * (b + copysign(root, b));
        distance_list[0u] = (q == 0.0) ? (-b / (2.0 * a)) : (q / a);
        distance_list[1u] = (q == 0.0) ? distance_list[0u] : (c / q);
    }

    optional<surface_hit_t> nearest;

    for(double distance : distance_list)
    {
        if(!isfinite(distance) || (distance <= 0.0))
        {
            continue;
        }

        vec3_t point = local_origin + (local_direction * distance);
        double horizontal = (curvature == 0.0) ? point.x : (atan2(curvature * point.x, 1.0 - (curvature * point.z)) / curvature);
        double left = ((horizontal / physical_width) + 0.5) * static_cast<double>(surface.width);
        double top = ((-point.y / physical_width) * static_cast<double>(surface.width)) + (static_cast<double>(surface.height) * 0.5);

        if(!isfinite(left) || !isfinite(top))
        {
            continue;
        }

        if(!outside && (((top < 0.0) || (top > static_cast<double>(surface.height))) || ((left < 0.0) || (left > static_cast<double>(surface.width)))))
        {
            continue;
        }

        if(!nearest || (distance < nearest->distance))
        {
            nearest = surface_hit_t{surface.id, distance, left, top};
        }
    }

    return nearest;
}

optional<surface_hit_t> service_runtime::find_pointer_hit(const u32string &hand, vec3_t origin, vec3_t direction, unordered_map<uint64_t, optional<pose_t>> &pose_cache, unordered_map<uint64_t, bool> &eligibility_cache, optional<surface_hit_t> *beam_target) const
{
    optional<surface_hit_t> hit;

    for(auto iterator = window_list.rbegin();iterator != window_list.rend();iterator++)
    {
        const auto &surface = *surface_map.at(*iterator);

        if(!surface.visible)
        {
            continue;
        }

        auto candidate = intersect(surface, origin, direction, false, pose_cache);

        if(candidate && (!hit || (candidate->distance < hit->distance)))
        {
            hit = candidate;
        }

        if(((beam_target && !candidate) && surface.enabled) && is_eligible(surface, hand, eligibility_cache))
        {
            auto margin = intersect(surface, origin, direction, true, pose_cache);

            if((margin && ((margin->left >= -BEAM_MARGIN_LOGICAL_PIXEL) && (margin->left <= (static_cast<double>(surface.width) + BEAM_MARGIN_LOGICAL_PIXEL)))) && ((margin->top >= -BEAM_MARGIN_LOGICAL_PIXEL) && (margin->top <= (static_cast<double>(surface.height) + BEAM_MARGIN_LOGICAL_PIXEL))))
            {
                if(!(*beam_target) || (margin->distance < (*beam_target)->distance))
                {
                    *beam_target = margin;
                }
            }
        }
    }

    if(hit)
    {
        const auto &surface = *surface_map.at(hit->window);

        if(!surface.enabled || !is_eligible(surface, hand, eligibility_cache))
        {
            if(beam_target)
            {
                *beam_target = hit;
            }

            hit.reset();
        }
    }

    return hit;
}

void service_runtime::release_surface_pointer(uint64_t id)
{
    release_screen_pointer(id);
    input->cancel_pointer(id);

    for(auto &[hand, pointer] : pointer_map)
    {
        if(pointer.beam_target && (pointer.beam_target->window == id))
        {
            pointer.beam_target.reset();
        }

        bool captured = pointer.capture && (pointer.capture->window == id);
        bool hovered = pointer.hover && (pointer.hover->window == id);

        if(captured || hovered)
        {
            pointer.filter = {};
            pointer.pinned = false;
            auto surface = get_surface_by_id(id);

            if(surface && input->is_session_live(surface->session))
            {
                send(surface->session, json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::pointer)}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}, {get_common_key(common_key_t::window), surface->local_id}, {get_common_key(common_key_t::lost), true}});
            }

            if(captured)
            {
                pointer.capture.reset();
                pointer.capture_lock_position = false;
            }

            if(hovered)
            {
                pointer.hover.reset();
            }

            pointer.needs_release = pointer.controller.trigger;
            pointer.grip_needs_release = pointer.controller.grip;
            pointer.previous = nullptr;
        }
    }
}

bool service_runtime::release_screen_keyboard(uint64_t id, bool return_on_submit)
{
    if((id == 0u) || (keyboard_window != id))
    {
        return true;
    }

    optional<bool> complete = confirm_screen_keyboard_release ? confirm_screen_keyboard_release(keyboard_screen) : optional<bool>{inject_screen_keyboard && inject_screen_keyboard(keyboard_screen, {}, {})};

    if(!complete.value_or(false))
    {
        next_keyboard_release = chrono::steady_clock::now() + KEYBOARD_RELEASE_INTERVAL;
        return return_on_submit && !complete.has_value();
    }

    keyboard_window = 0u;
    next_keyboard_release = {};
    return true;
}

bool service_runtime::release_screen_pointer(uint64_t id)
{
    if((id == 0u) || (pointer_window != id))
    {
        return true;
    }

    bool complete = confirm_screen_pointer_release ? confirm_screen_pointer_release(pointer_screen).value_or(false) : (inject_screen_pointer && inject_screen_pointer(pointer_screen, 0.0, 0.0, "release", 0, false));

    if(!complete)
    {
        pointer_release_pending = true;
        return false;
    }

    pointer_window = 0u;
    pointer_press_count = 0u;
    pointer_release_pending = false;
    return true;
}

void service_runtime::close_surface(uint64_t id)
{
    release_screen_keyboard(id);
    auto item = get_surface_by_id(id);

    if(!item)
    {
        return;
    }

    release_surface_pointer(id);
    input->invalidate_window(id);

    if(auto session = session_map.find(item->session); session != session_map.end())
    {
        session->second.erase(item->local_id);
    }

    if(auto tracking = tracking_message_cache.find(item->session); tracking != tracking_message_cache.end())
    {
        tracking->second = nullptr;
    }

    erase(window_list, id);
    surface_map.erase(id);
}

void service_runtime::arrange_startup_surface(window_surface_t &surface, const unordered_map<uint64_t, shared_ptr<window_surface_t>> &pending_map)
{
    if(surface.startup_position_applied)
    {
        return;
    }

    if(surface.auxiliary || (surface.startup_position == surface_startup_position_t::none))
    {
        surface.startup_position_applied = true;
        return;
    }

    auto head = frame_map.at(HEAD_REFERENCE);

    if((!head && tracking_suspended) && ((surface.reference == reference_type_key_t::world) && world_head_reference))
    {
        head = world_origin * (*world_head_reference);
    }

    REQUIRE(head.has_value() && head->is_finite(), error_key_t::startup_placement_invalid);
    window_surface_t reference_surface;
    reference_surface.reference = surface.reference;
    unordered_map<uint64_t, optional<pose_t>> pose_cache;
    auto reference = resolve_pose(reference_surface, pose_cache);
    REQUIRE(reference.has_value(), error_key_t::startup_placement_invalid);
    double width = get_physical_width(surface);
    double height = (static_cast<double>(surface.height) / static_cast<double>(surface.width)) * width;
    double distance = max(DEFAULT_WORLD_DISTANCE, max(width, height));
    pose_t center = (*head) * pose_t{vec3_t{0.0, 0.0, -distance}, quat_t{}};
    shared_ptr<window_surface_t> owner;

    if(surface.startup_owner != 0u)
    {
        if(auto found = pending_map.find(surface.startup_owner); found != pending_map.end())
        {
            owner = found->second;
            REQUIRE(owner.get() != &surface, error_key_t::unknown_object);
            REQUIRE(owner->startup_position_applied, error_key_t::unknown_object);
        }
        else
        {
            owner = get_surface_by_id(find_surface(surface.session, surface.startup_owner));
        }

        REQUIRE(owner && !owner->auxiliary, error_key_t::unknown_object);
        auto owner_center = get_world_pose(*owner);
        REQUIRE(owner_center.has_value(), error_key_t::startup_placement_invalid);
        center = *owner_center;
    }
    else
    {
        auto previous = get_surface_by_id(get_current_window_id());

        if(((previous && previous->visible) && !previous->auxiliary) && (previous->id != surface.id))
        {
            if(auto previous_center = get_world_pose(*previous))
            {
                owner = previous;
                center = *previous_center;
            }
        }
    }

    vector<const window_surface_t *> candidate_list;
    candidate_list.reserve(window_list.size() + pending_map.size());

    for(uint64_t id : window_list)
    {
        const window_surface_t *candidate = surface_map.at(id).get();

        if(candidate->session == surface.session)
        {
            if(auto found = pending_map.find(candidate->local_id); found != pending_map.end())
            {
                candidate = found->second.get();
            }
        }

        candidate_list.push_back(candidate);
    }

    for(const auto &[id, candidate] : pending_map)
    {
        if(candidate->id == 0u)
        {
            candidate_list.push_back(candidate.get());
        }
    }

    pose_t inverse = center.get_inverse();
    double head_depth = inverse.transform_point(head->position).z;
    double direction = (head_depth < 0.0) ? -1.0 : 1.0;
    double eye_distance = abs(head_depth);
    double depth = owner ? min(STARTUP_DEPTH_SEPARATION, eye_distance * 0.5) : 0.0;
    const double NORMAL_THRESHOLD = cos(STARTUP_PARALLEL_ANGLE_DEGREE * (numbers::pi_v<double> / 180.0));

    for(const auto *candidate : candidate_list)
    {
        if(((candidate == &surface) || (candidate->auxiliary || !candidate->visible)) || ((candidate->startup_position == surface_startup_position_t::center) && !candidate->startup_position_applied))
        {
            continue;
        }

        auto candidate_center = get_world_pose(*candidate);

        if(!candidate_center)
        {
            continue;
        }

        pose_t relative = inverse * (*candidate_center);
        vec3_t normal = relative.rotation.rotate(vec3_t{0.0, 0.0, 1.0});

        if(abs(normal.z) < NORMAL_THRESHOLD)
        {
            continue;
        }

        double candidate_width = get_physical_width(*candidate);
        double candidate_height = (static_cast<double>(candidate->height) / static_cast<double>(candidate->width)) * candidate_width;
        vec3_t horizontal = relative.rotation.rotate(vec3_t{1.0, 0.0, 0.0});
        vec3_t vertical = relative.rotation.rotate(vec3_t{0.0, 1.0, 0.0});
        double half_width = ((abs(horizontal.x) * candidate_width) + (abs(vertical.x) * candidate_height)) * 0.5;
        double half_height = ((abs(horizontal.y) * candidate_width) + (abs(vertical.y) * candidate_height)) * 0.5;

        if((abs(relative.position.x) >= (half_width + (width * 0.5))) || (abs(relative.position.y) >= (half_height + (height * 0.5))))
        {
            continue;
        }

        double half_depth = ((abs(horizontal.z) * candidate_width) + (abs(vertical.z) * candidate_height)) * 0.5;
        double candidate_depth = (relative.position.z * direction) + half_depth;

        if(candidate_depth < eye_distance)
        {
            double separation = min(STARTUP_DEPTH_SEPARATION, (eye_distance - candidate_depth) * 0.5);
            depth = max(depth, candidate_depth + separation);
        }
    }

    center.position = center.transform_point(vec3_t{0.0, 0.0, depth * direction});
    pose_t anchor = center * pose_t{vec3_t{-width * 0.5, height * 0.5, 0.0}, quat_t{}};
    pose_t local = reference->get_inverse() * anchor;
    REQUIRE(local.is_finite(), error_key_t::finite_number_required);
    surface.position = local.position;
    surface.rotation = local.rotation.get_normalized().get_euler_angle_vector();
    surface.startup_position_applied = true;
}

json service_runtime::present(uint64_t session, const json &request)
{
    const auto &description_list = request.at(get_request_key(request_key_t::window_list));
    REQUIRE(description_list.is_array(), error_key_t::array_required);
    vector<shared_ptr<window_surface_t>> surface_list;
    unordered_set<uint64_t> surface_id_set;
    auto role = provider.get_role(session);

    for(const auto &description : description_list)
    {
        REQUIRE(description.is_object(), error_key_t::object_required, string(get_request_key(request_key_t::window_list)));
        uint64_t local_id = read_unsigned(description.at(get_common_key(common_key_t::window)), get_common_key(common_key_t::window));
        REQUIRE(surface_id_set.insert(local_id).second, error_key_t::duplicate_property);
        auto next = make_shared<window_surface_t>();

        if(auto owner = session_map.find(session); owner != session_map.end())
        {
            if(auto existing = owner->second.find(local_id); existing != owner->second.end())
            {
                *next = *surface_map.at(existing->second);
            }
        }

        next->session = session;
        next->local_id = local_id;
        bool created = next->id == 0u;
        bool visual_changed = created;
        optional<reference_type_key_t> reference = next->reference;
        REQUIRE(!created || description.contains(get_request_key(request_key_t::metadata)), error_key_t::object_required, string(get_request_key(request_key_t::metadata)));

        if(description.contains(get_request_key(request_key_t::metadata)))
        {
            const auto &metadata = description.at(get_request_key(request_key_t::metadata));
            REQUIRE(metadata.is_object(), error_key_t::object_required, string(get_request_key(request_key_t::metadata)));

            for(common_key_t key : {common_key_t::width, common_key_t::height, common_key_t::physical_scale})
            {
                REQUIRE(!created || metadata.contains(get_common_key(key)), error_key_t::positive_rect_required);
            }

            if(metadata.contains(get_common_key(common_key_t::width)))
            {
                uint64_t value = read_unsigned(metadata.at(get_common_key(common_key_t::width)), get_common_key(common_key_t::width));
                visual_changed = visual_changed || (next->width != value);
                next->width = value;
            }

            if(metadata.contains(get_common_key(common_key_t::height)))
            {
                uint64_t value = read_unsigned(metadata.at(get_common_key(common_key_t::height)), get_common_key(common_key_t::height));
                visual_changed = visual_changed || (next->height != value);
                next->height = value;
            }

            if(metadata.contains(get_common_key(common_key_t::physical_scale)))
            {
                next->physical_scale = read_number(metadata.at(get_common_key(common_key_t::physical_scale)), get_common_key(common_key_t::physical_scale));
            }

            if(metadata.contains(get_common_key(common_key_t::curvature)))
            {
                next->curvature = read_number(metadata.at(get_common_key(common_key_t::curvature)), get_common_key(common_key_t::curvature));
            }

            for(common_key_t key : {common_key_t::visible, common_key_t::enabled, common_key_t::auxiliary})
            {
                auto name = get_common_key(key);

                if(metadata.contains(name))
                {
                    REQUIRE(metadata.at(name).is_boolean(), error_key_t::control_focus_failed);
                    bool value = metadata.at(name).get<bool>();

                    if(key == common_key_t::visible)
                    {
                        next->visible = value;
                    }
                    else if(key == common_key_t::enabled)
                    {
                        next->enabled = value;
                    }
                    else
                    {
                        next->auxiliary = value;
                    }
                }
            }

            for(common_key_t key : {common_key_t::name, common_key_t::title, common_key_t::reference})
            {
                if((key == common_key_t::reference) && (role || next->auxiliary))
                {
                    continue;
                }

                auto name = get_common_key(key);

                if(metadata.contains(name))
                {
                    REQUIRE(metadata.at(name).is_string(), error_key_t::control_focus_failed);
                    auto value = convert_str_to_u32str(metadata.at(name).get_ref<const string &>());

                    if(key == common_key_t::name)
                    {
                        next->name = move(value);
                    }
                    else if(key == common_key_t::title)
                    {
                        next->title = move(value);
                    }
                    else
                    {
                        reference = parse_reference_type_key(metadata.at(name).get_ref<const string &>());
                    }
                }
            }

            if(!role && !next->auxiliary)
            {
                if(auto hint = metadata.find(get_common_key(common_key_t::startup_position)); hint != metadata.end())
                {
                    REQUIRE(hint->is_string(), error_key_t::string_required);
                    auto value = magic_enum::enum_cast<surface_startup_position_t>(hint->get_ref<const string &>());
                    REQUIRE(value.has_value(), error_key_t::startup_placement_invalid);

                    if(!next->startup_position_applied)
                    {
                        next->startup_position = *value;
                    }
                }

                if(auto hint = metadata.find(get_common_key(common_key_t::startup_owner)); hint != metadata.end())
                {
                    uint64_t value = read_unsigned(*hint, get_common_key(common_key_t::startup_owner));

                    if(!next->startup_position_applied)
                    {
                        next->startup_owner = value;
                    }
                }
            }

            if(metadata.contains(get_common_key(common_key_t::position)))
            {
                next->position = decode_vec3(metadata.at(get_common_key(common_key_t::position)), get_common_key(common_key_t::position));
            }

            if(metadata.contains(get_common_key(common_key_t::rotation)))
            {
                next->rotation = decode_vec3(metadata.at(get_common_key(common_key_t::rotation)), get_common_key(common_key_t::rotation));
            }
        }

        REQUIRE((next->width > 0u) && (next->height > 0u), error_key_t::positive_rect_required);
        REQUIRE(isfinite(next->physical_scale) && (next->physical_scale > 0.0), error_key_t::physical_scale_invalid);

        if(role)
        {
            next->auxiliary = true;
        }

        if(next->auxiliary)
        {
            next->reference = reference_type_key_t::world;
        }
        else
        {
            REQUIRE(reference.has_value(), error_key_t::invalid_reference_object);
            next->reference = *reference;
        }

        double physical_width = get_physical_width(*next);
        REQUIRE(isfinite(physical_width) && (physical_width > 0.0), error_key_t::physical_scale_invalid);
        REQUIRE((next->curvature >= 0.0) && ((next->curvature * physical_width) < (2.0 * numbers::pi_v<double>)), error_key_t::curvature_invalid);

        if(description.contains(get_request_key(request_key_t::order)))
        {
            const auto &value_list = description.at(get_request_key(request_key_t::order));
            REQUIRE(value_list.is_array(), error_key_t::array_required);
            vector<uint64_t> order;
            order.reserve(value_list.size());

            for(const auto &value : value_list)
            {
                order.push_back(read_unsigned(value, get_request_key(request_key_t::order)));
            }

            visual_changed = visual_changed || (next->order != order);
            next->order = move(order);
        }

        unordered_set<uint64_t> submitted_node_id_set;

        if(description.contains(get_request_key(request_key_t::node_list)))
        {
            const auto &node_list = description.at(get_request_key(request_key_t::node_list));
            REQUIRE(node_list.is_array(), error_key_t::array_required);

            for(const auto &node : node_list)
            {
                REQUIRE(node.is_object(), error_key_t::object_required);
                uint64_t node_id = read_unsigned(node.at(get_request_key(request_key_t::node)), get_request_key(request_key_t::node));
                REQUIRE(submitted_node_id_set.insert(node_id).second, error_key_t::duplicate_property);
                const auto &command_list = node.at(get_request_key(request_key_t::command_list));
                REQUIRE(command_list.is_array(), error_key_t::array_required);
                next->node_map[node_id] = make_shared<const drawing_command_list>(drawing_reader::decode(command_list));
                visual_changed = true;
            }
        }

        unordered_set<uint64_t> ordered_node_id_set;

        for(uint64_t id : next->order)
        {
            REQUIRE(next->node_map.contains(id), error_key_t::unknown_object);
            REQUIRE(ordered_node_id_set.insert(id).second, error_key_t::duplicate_property);
        }

        for(uint64_t node_id : submitted_node_id_set)
        {
            REQUIRE(ordered_node_id_set.contains(node_id), error_key_t::unknown_object);
        }

        erase_if(next->node_map, [&](const auto &entry)
        {
            return !ordered_node_id_set.contains(entry.first);
        });

        if(visual_changed)
        {
            next->revision++;
        }

        surface_list.push_back(move(next));
    }

    unordered_map<uint64_t, shared_ptr<window_surface_t>> pending_map;
    unordered_set<uint64_t> startup_id_set;

    for(const auto &next : surface_list)
    {
        pending_map.emplace(next->local_id, next);

        if((!next->auxiliary && !next->startup_position_applied) && (next->startup_position == surface_startup_position_t::center))
        {
            startup_id_set.insert(next->local_id);
        }
    }

    unordered_set<uint64_t> resolving_set;

    for(auto &next : surface_list)
    {
        vector<window_surface_t *> placement_stack{next.get()};

        while(!placement_stack.empty())
        {
            auto &current = *placement_stack.back();

            if(current.startup_position_applied)
            {
                placement_stack.pop_back();
                continue;
            }

            resolving_set.insert(current.local_id);

            if((!current.auxiliary && (current.startup_position == surface_startup_position_t::center)) && (current.startup_owner != 0u))
            {
                if(auto owner = pending_map.find(current.startup_owner); (owner != pending_map.end()) && !owner->second->startup_position_applied)
                {
                    REQUIRE(!resolving_set.contains(owner->first), error_key_t::unknown_object);
                    placement_stack.push_back(owner->second.get());
                    continue;
                }
            }

            arrange_startup_surface(current, pending_map);
            resolving_set.erase(current.local_id);
            placement_stack.pop_back();
        }
    }

    json placement_list = json::array();

    for(const auto &next : surface_list)
    {
        if(startup_id_set.contains(next->local_id))
        {
            placement_list.push_back(json{{get_common_key(common_key_t::window), next->local_id}, {get_common_key(common_key_t::position), encode_vec3(next->position)}, {get_common_key(common_key_t::rotation), encode_vec3(next->rotation)}});
        }
    }

    for(auto &next : surface_list)
    {
        if(next->id == 0u)
        {
            REQUIRE(next_id != 0u, error_key_t::unknown_object);
            next->id = next_id++;
            session_map[session][next->local_id] = next->id;
            window_list.push_back(next->id);
        }

        uint64_t id = next->id;
        bool interactive = next->visible && next->enabled;
        auto previous = get_surface_by_id(id);

        if((next->visible && (!previous || !previous->visible)) || (previous && (previous->auxiliary != next->auxiliary)))
        {
            if(auto tracking = tracking_message_cache.find(session); tracking != tracking_message_cache.end())
            {
                tracking->second = nullptr;
            }
        }

        surface_map.insert_or_assign(id, move(next));

        if(!interactive)
        {
            release_surface_pointer(id);
        }

        auto surface = surface_map.at(id);

        if(!interactive || surface->auxiliary)
        {
            input->invalidate_window(id);
        }
    }

    return placement_list.empty() ? json(nullptr) : json{{get_common_key(common_key_t::window_list), move(placement_list)}};
}

json service_runtime::dispatch(uint64_t session, const json &request, process_identity_t process, optional<operation_key_t> operation)
{
    if(operation == operation_key_t::application_list)
    {
        REQUIRE(static_cast<bool>(list_application), error_key_t::unknown_protocol_operation);
        return list_application(session, process);
    }

    if(operation == operation_key_t::application_terminate)
    {
        uint64_t target = read_unsigned(request.at(get_common_key(common_key_t::target_session_id)), get_common_key(common_key_t::target_session_id));

        if(auto found = request.find(get_common_key(common_key_t::window)); found != request.end())
        {
            REQUIRE(static_cast<bool>(close_application_window), error_key_t::unknown_protocol_operation);
            uint64_t window = read_unsigned(*found, get_common_key(common_key_t::window));
            return close_application_window(session, process, target, window);
        }

        REQUIRE(static_cast<bool>(terminate_application), error_key_t::unknown_protocol_operation);
        return terminate_application(session, process, target);
    }

    if(operation == operation_key_t::present)
    {
        return present(session, request);
    }

    if(operation == operation_key_t::surface_close)
    {
        uint64_t local_id = read_unsigned(request.at(get_common_key(common_key_t::window)), get_common_key(common_key_t::window));
        auto client = session_map.find(session);

        if(client != session_map.end())
        {
            auto found = client->second.find(local_id);

            if(found != client->second.end())
            {
                close_surface(found->second);
                record_closed_window(session, local_id);
                return nullptr;
            }
        }

        REQUIRE(is_closed_window(session, local_id), error_key_t::unknown_object);
        return nullptr;
    }

    if(operation == operation_key_t::pointer_capture)
    {
        auto &pointer = pointer_map.at(convert_str_to_u32str(request.at(get_common_key(common_key_t::hand)).get<string>()));
        uint64_t id = find_surface(session, read_unsigned(request.at(get_common_key(common_key_t::window)), get_common_key(common_key_t::window)));
        bool trigger_pressed = pointer.controller.trigger && !pointer.needs_release;
        bool grip_pressed = pointer.controller.grip && !pointer.grip_needs_release;

        if((!trigger_pressed && !grip_pressed) || (!pointer.hover || (pointer.hover->window != id)))
        {
            return false;
        }

        auto lock_position = request.find(get_common_key(common_key_t::lock_position));
        REQUIRE((lock_position == request.end()) || lock_position->is_boolean(), error_key_t::control_focus_failed);
        bool locked = request.value(get_common_key(common_key_t::lock_position), false);
        auto capture = *pointer.hover;
        const auto &surface = *surface_map.at(id);
        auto read_anchor = [&](common_key_t key, double position, double extent) -> optional<surface_hit_t::anchor_t>
        {
            auto value = request.find(get_common_key(key));

            if(value == request.end())
            {
                return nullopt;
            }

            REQUIRE(locked && value->is_string(), error_key_t::control_focus_failed);
            const auto &name = value->get_ref<const string &>();
            REQUIRE(((name == "min") || (name == "center")) || (name == "max"), error_key_t::control_focus_failed);
            double fraction = (name == "center") ? 0.5 : ((name == "max") ? 1.0 : 0.0);
            return surface_hit_t::anchor_t{fraction, position - (extent * fraction)};
        };

        capture.anchor_x = read_anchor(common_key_t::lock_anchor_x, capture.left, static_cast<double>(surface.width));
        capture.anchor_y = read_anchor(common_key_t::lock_anchor_y, capture.top, static_cast<double>(surface.height));
        pointer.capture = capture;
        pointer.capture_lock_position = locked;
        return nullptr;
    }

    if(operation == operation_key_t::pointer_release)
    {
        auto &pointer = pointer_map.at(convert_str_to_u32str(request.at(get_common_key(common_key_t::hand)).get<string>()));

        if(pointer.capture && (surface_map.at(pointer.capture->window)->session == session))
        {
            pointer.capture.reset();
            pointer.capture_lock_position = false;
        }

        return nullptr;
    }

    if(operation == operation_key_t::screen_keyboard_input)
    {
        REQUIRE(!provider.get_role(session).has_value(), error_key_t::invalid_input_provider_role);
        REQUIRE(static_cast<bool>(inject_screen_keyboard), error_key_t::unknown_protocol_operation);
        uint64_t id = find_surface(session, read_unsigned(request.at(get_common_key(common_key_t::window)), get_common_key(common_key_t::window)));
        uint64_t screen_id = read_unsigned(request.at(get_common_key(common_key_t::screen_id)), get_common_key(common_key_t::screen_id));

        if(request.value(get_common_key(common_key_t::action), string{}) == "release")
        {
            return (keyboard_screen != screen_id) || release_screen_keyboard(id, true);
        }

        REQUIRE((id != 0u) && (id == get_current_window_id()), error_key_t::control_focus_failed);
        auto type = parse_event_type_key(request.value(get_common_key(common_key_t::event_type), string{}));
        desktop_keyboard_command_t command;
        string_view value;

        if(type == event_type_key_t::ime_submit)
        {
            command.action = desktop_keyboard_action_t::submit_text;
            const auto &text = request.at(get_common_key(common_key_t::text));
            REQUIRE(text.is_string(), error_key_t::string_required);
            value = text.get_ref<const string &>();
            REQUIRE(value.size() <= desktop_keyboard_command_t::MAXIMUM_TEXT_SIZE, error_key_t::string_required);
        }
        else
        {
            REQUIRE((type == event_type_key_t::key_down) || (type == event_type_key_t::key_up), error_key_t::unknown_protocol_operation);
            command.action = (type == event_type_key_t::key_down) ? desktop_keyboard_action_t::key_down : desktop_keyboard_action_t::key_up;
            auto scan_name = get_common_key(common_key_t::scan_code);

            if(request.contains(scan_name))
            {
                uint64_t scan_code = read_unsigned(request.at(scan_name), scan_name);
                REQUIRE((scan_code != 0u) && (scan_code <= 0xffffu), error_key_t::number_required);
                REQUIRE(!request.contains(get_common_key(common_key_t::key)), error_key_t::unknown_protocol_operation);
                command.scan_code = static_cast<uint32_t>(scan_code);
            }
            else
            {
                const auto &key = request.at(get_common_key(common_key_t::key));
                REQUIRE(key.is_string(), error_key_t::string_required);
                value = key.get_ref<const string &>();
                REQUIRE(!value.empty() && (value.size() <= desktop_keyboard_command_t::MAXIMUM_KEY_SIZE), error_key_t::string_required);
            }

            command.modifier_mask = (request.value(get_common_key(common_key_t::shift), false) ? desktop_keyboard_command_t::SHIFT : 0u) | (request.value(get_common_key(common_key_t::ctrl), false) ? desktop_keyboard_command_t::CONTROL : 0u);
            command.modifier_mask |= (request.value(get_common_key(common_key_t::alt), false) ? desktop_keyboard_command_t::ALT : 0u) | (request.value(get_common_key(common_key_t::meta), false) ? desktop_keyboard_command_t::META : 0u);
        }

        if((next_keyboard_release != chrono::steady_clock::time_point{}) && !release_screen_keyboard(keyboard_window))
        {
            return false;
        }

        bool owns_keyboard = (keyboard_window == id) && (keyboard_screen == screen_id);

        if(command.action == desktop_keyboard_action_t::key_up)
        {
            return !owns_keyboard || inject_screen_keyboard(screen_id, command, value);
        }

        if(!owns_keyboard && !release_screen_keyboard(keyboard_window))
        {
            return false;
        }

        if(command.action == desktop_keyboard_action_t::key_down)
        {
            keyboard_window = id;
            keyboard_screen = screen_id;
        }

        return inject_screen_keyboard(screen_id, command, value);
    }

    if(operation == operation_key_t::screen_pointer_input)
    {
        REQUIRE(!provider.get_role(session).has_value(), error_key_t::invalid_input_provider_role);
        REQUIRE(static_cast<bool>(inject_screen_pointer), error_key_t::unknown_protocol_operation);
        uint64_t id = find_surface(session, read_unsigned(request.at(get_common_key(common_key_t::window)), get_common_key(common_key_t::window)));
        auto surface = get_surface_by_id(id);
        REQUIRE((surface && surface->visible) && surface->enabled, error_key_t::unknown_object);
        uint64_t screen_id = read_unsigned(request.at(get_common_key(common_key_t::screen_id)), get_common_key(common_key_t::screen_id));
        double horizontal = read_number(request.at(get_common_key(common_key_t::x)), get_common_key(common_key_t::x));
        double vertical = read_number(request.at(get_common_key(common_key_t::y)), get_common_key(common_key_t::y));
        REQUIRE(((horizontal >= 0.0) && (horizontal <= 1.0)) && ((vertical >= 0.0) && (vertical <= 1.0)), error_key_t::number_required);
        const auto &action = request.at(get_common_key(common_key_t::action));
        REQUIRE(action.is_string(), error_key_t::string_required);
        auto name = action.get_ref<const string &>();
        REQUIRE(((name == "move") || (name == "down")) || ((name == "up") || (name == "scroll")), error_key_t::unknown_protocol_operation);
        const auto &step_value = request.value(get_common_key(common_key_t::steps), json(int64_t{}));
        REQUIRE(step_value.is_number_integer() && (!step_value.is_number_unsigned() || (step_value.get<uint64_t>() <= static_cast<uint64_t>(numeric_limits<int64_t>::max()))), error_key_t::number_required, string(get_common_key(common_key_t::steps)));
        int64_t steps = step_value.get<int64_t>();
        bool horizontal_scroll = request.value(get_common_key(common_key_t::horizontal), false);

        if(pointer_release_pending && !release_screen_pointer(pointer_window))
        {
            return false;
        }

        bool owns_pointer = (pointer_window == id) && (pointer_screen == screen_id);

        if(name == "up")
        {
            if(!owns_pointer)
            {
                return true;
            }

            pointer_press_count--;

            if(pointer_press_count != 0u)
            {
                return true;
            }

            if(inject_screen_pointer(screen_id, horizontal, vertical, name, steps, horizontal_scroll))
            {
                if(confirm_screen_pointer_release)
                {
                    pointer_release_pending = true;
                }
                else
                {
                    pointer_window = 0u;
                }

                return true;
            }

            return release_screen_pointer(id);
        }

        if(name == "down")
        {
            if(owns_pointer)
            {
                pointer_press_count++;
                return true;
            }

            if(!release_screen_pointer(pointer_window) || !inject_screen_pointer(screen_id, horizontal, vertical, name, steps, horizontal_scroll))
            {
                return false;
            }

            pointer_window = id;
            pointer_screen = screen_id;
            pointer_press_count = 1u;
            return true;
        }

        return inject_screen_pointer(screen_id, horizontal, vertical, name, steps, horizontal_scroll);
    }

    if(operation == operation_key_t::input_provider_list)
    {
        return provider.get_provider_list(provider.get_role(session) ? 0u : session);
    }

    if((operation == operation_key_t::input_provider_start) || (operation == operation_key_t::input_provider_select))
    {
        uint64_t id = read_unsigned(request.at(get_common_key(common_key_t::provider_id)), get_common_key(common_key_t::provider_id));
        auto make_default = request.find(get_request_key(request_key_t::default_provider));
        REQUIRE((make_default == request.end()) || make_default->is_boolean(), error_key_t::input_provider_configuration_invalid, string{});
        bool select_default = (operation == operation_key_t::input_provider_select) && request.value(get_request_key(request_key_t::default_provider), false);

        if(select_default)
        {
            provider.verify_default_provider(id);
        }

        bool started = (operation == operation_key_t::input_provider_start) ? provider.start_provider(id) : provider.select_session_provider(session, id);
        REQUIRE(started, error_key_t::input_provider_start_failed, to_string(id));

        if(select_default)
        {
            provider.set_default_provider(id);
        }

        return true;
    }

    if(operation == operation_key_t::input_provider_register)
    {
        const auto &role = request.at(get_request_key(request_key_t::role));
        REQUIRE(role.is_string(), error_key_t::invalid_input_provider_role);
        auto selected_role = parse_provider_role_key(role.get_ref<const string &>());
        REQUIRE(selected_role.has_value(), error_key_t::invalid_input_provider_role);
        string language = "en";

        if((*selected_role) == provider_role_key_t::ime)
        {
            if(auto field = request.find(get_common_key(common_key_t::language)); field != request.end())
            {
                REQUIRE(field->is_string(), error_key_t::invalid_input_provider_role);
                language = field->get_ref<const string &>();
            }

            REQUIRE(!language.empty(), error_key_t::invalid_input_provider_role);
            convert_str_to_u32str(language);
        }

        u32string name = convert_str_to_u32str(request.value(get_common_key(common_key_t::name), string{}));
        REQUIRE(!input->has_input_area(session), error_key_t::control_focus_failed);

        for(const auto &[local_id, global_id] : session_map[session])
        {
            REQUIRE(surface_map.at(global_id)->auxiliary, error_key_t::invalid_input_provider_role);
        }

        provider.register_provider(session, process, *selected_role, name, request.value(get_request_key(request_key_t::default_provider), false), language);
        return nullptr;
    }

    if(operation == operation_key_t::input_provider_send)
    {
        input->forward_provider_event(session, request.at(get_request_key(request_key_t::event)));
        return nullptr;
    }

    if(operation == operation_key_t::clipboard_get)
    {
        auto value = get_clipboard ? get_clipboard() : nullopt;
        return value ? json(convert_u32str_to_str(*value)) : json(nullptr);
    }

    if(operation == operation_key_t::clipboard_set)
    {
        return set_clipboard && set_clipboard(convert_str_to_u32str(request.at(get_common_key(common_key_t::text)).get<string>()));
    }

    if((operation == operation_key_t::settings_get) || (operation == operation_key_t::settings_set))
    {
        string name = request.at(get_common_key(common_key_t::name)).get<string>();
        auto setting = parse_setting_key(name);
        REQUIRE(setting.has_value(), error_key_t::unknown_host_setting);
        auto &value = (setting == setting_key_t::laser_position_offset) ? laser_position_offset : laser_rotation_offset;

        if(operation == operation_key_t::settings_set)
        {
            value = decode_vec3(request.at(get_response_key(response_key_t::value)), name);
        }

        return encode_vec3(value);
    }

    if(operation == operation_key_t::ping)
    {
        auto found = session_map.find(session);
        return json{{get_response_key(response_key_t::window_count), (found != session_map.end()) ? found->second.size() : 0u}};
    }

    if(operation == operation_key_t::body_reset)
    {
        bool reset = reset_body_center();

        if(reset)
        {
            publish_tracking();
        }

        return reset;
    }

    fail(error_key_t::unknown_protocol_operation);
}

service_runtime::service_runtime()
{
    frame_map.emplace(HEAD_REFERENCE, nullopt);
    frame_map.emplace(LEFT_REFERENCE, nullopt);
    frame_map.emplace(RIGHT_REFERENCE, nullopt);
    pointer_map.emplace(LEFT_REFERENCE, surface_pointer_t{});
    pointer_map.emplace(RIGHT_REFERENCE, surface_pointer_t{});
    input = make_unique<input_router>(*this);

    provider.before_active_changed = [this](provider_role_key_t role, uint64_t previous, uint64_t next)
    {
        return input->prepare_activation(role, previous, next);
    };

    provider.on_changed = [this]()
    {
        input->handle_provider_changed();
    };
}

service_runtime::~service_runtime() = default;

optional<pose_t> service_runtime::get_body_pose() const
{
    const auto &head = frame_map.at(HEAD_REFERENCE);

    if(!head || !body_reference_rotation)
    {
        return nullopt;
    }

    vec3_t neck_offset = head->rotation.rotate(BODY_HEAD_TO_NECK_OFFSET) - body_reference_rotation->rotate(BODY_HEAD_TO_NECK_OFFSET);
    return pose_t{head->position + neck_offset, *body_reference_rotation};
}

bool service_runtime::reset_body_center()
{
    const auto &head = frame_map.at(HEAD_REFERENCE);

    if(!head)
    {
        return false;
    }

    body_reference_rotation = head->rotation.get_normalized();
    return true;
}

bool service_runtime::initialize_world_origin()
{
    if(calibrated)
    {
        return true;
    }

    const auto &head = frame_map.at(HEAD_REFERENCE);

    if(!head || !head->is_finite())
    {
        return false;
    }

    world_origin = pose_t{head->position + vec3_t{0.0, 0.0, -DEFAULT_WORLD_DISTANCE}, quat_t{}};
    world_head_reference = world_origin.get_inverse() * pose_t{head->position, head->rotation.get_normalized()};
    calibrated = true;
    return true;
}

bool service_runtime::reset_world_origin()
{
    const auto &head = frame_map.at(HEAD_REFERENCE);

    if(!head || !head->is_finite())
    {
        return false;
    }

    pose_t current{head->position, head->rotation.get_normalized()};

    if(!world_head_reference)
    {
        world_head_reference = pose_t{vec3_t{0.0, 0.0, DEFAULT_WORLD_DISTANCE}, quat_t{}};
    }

    pose_t next = current * world_head_reference->get_inverse();

    if(!next.is_finite())
    {
        return false;
    }

    world_origin = next;
    calibrated = true;
    world_marker_deadline = chrono::steady_clock::now() + WORLD_MARKER_DURATION;
    return true;
}

void service_runtime::update_head_pose(const optional<pose_t> &value)
{
    tracking_suspended = false;
    frame_map.at(HEAD_REFERENCE) = value;

    if(value && !body_reference_rotation)
    {
        reset_body_center();
    }
}

void service_runtime::suspend_tracking()
{
    tracking_suspended = true;
    frame_map.at(HEAD_REFERENCE).reset();
    release_screen_pointer(pointer_window);
    hidden_tracking_next_map.clear();

    for(const auto &hand : {LEFT_REFERENCE, RIGHT_REFERENCE})
    {
        frame_map.at(hand).reset();
        handle_pointer_lost(hand);
        update_global_pointer(hand, {});
    }

    publish_tracking();
}

shared_ptr<window_surface_t> service_runtime::get_surface_by_id(uint64_t id) const
{
    auto found = surface_map.find(id);
    return (found == surface_map.end()) ? nullptr : found->second;
}

json service_runtime::get_session_window_list(uint64_t session) const
{
    json result = json::array();

    for(uint64_t id : window_list)
    {
        auto found = surface_map.find(id);

        if(((found == surface_map.end()) || (found->second->session != session)) || found->second->auxiliary)
        {
            continue;
        }

        const auto &surface = *found->second;
        result.push_back(json{{get_common_key(common_key_t::id), surface.id}, {get_common_key(common_key_t::name), convert_u32str_to_str(surface.name)}, {get_common_key(common_key_t::title), convert_u32str_to_str(surface.title)}, {get_common_key(common_key_t::visible), surface.visible}});
    }

    return result;
}

optional<pose_t> service_runtime::get_world_pose(const window_surface_t &surface) const
{
    unordered_map<uint64_t, optional<pose_t>> pose_cache;
    return get_center_pose(surface, pose_cache);
}

void service_runtime::execute(uint64_t session, const json &request, function<void(const json &)> respond, process_identity_t process)
{
    json response;

    try
    {
        REQUIRE(request.is_object(), error_key_t::object_required);
        REQUIRE(request.at(get_request_key(request_key_t::op)).is_string(), error_key_t::unknown_protocol_operation);
        auto operation = parse_operation_key(request.at(get_request_key(request_key_t::op)).get_ref<const string &>());

        if(input->handle_operation(session, request, respond, process, operation))
        {
            return;
        }

        if((operation == operation_key_t::clipboard_get) && read_clipboard_async)
        {
            read_clipboard_async(respond);
            return;
        }

        auto value = dispatch(session, request, process, operation);
        response = json{{get_response_key(response_key_t::ok), true}, {get_response_key(response_key_t::value), move(value)}};
    }
    catch(const exception &error)
    {
        response = json{{get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), encode_error_payload(error)}};
    }

    respond(response);
}

void service_runtime::disconnect(uint64_t session)
{
    input->disconnect(session);
    auto found = session_map.find(session);

    if(found != session_map.end())
    {
        vector<uint64_t> surface_id_list;

        for(const auto &[local_id, id] : found->second)
        {
            surface_id_list.push_back(id);
        }

        for(auto id : surface_id_list)
        {
            close_surface(id);
        }

        session_map.erase(session);
    }

    tracking_message_cache.erase(session);
    hidden_tracking_next_map.erase(session);
    closed_range_map.erase(session);
}

void service_runtime::shutdown()
{
    release_screen_pointer(pointer_window);
    release_screen_keyboard(keyboard_window);
    input->shutdown();
    provider.shutdown();
    surface_map.clear();
    window_list.clear();
    session_map.clear();
    closed_range_map.clear();
    tracking_message_cache.clear();
    hidden_tracking_next_map.clear();

    for(auto &[hand, pointer] : pointer_map)
    {
        pointer.hover.reset();
        pointer.capture.reset();
        pointer.capture_lock_position = false;
        pointer.beam_target.reset();
        pointer.previous = nullptr;
        pointer.needs_release = pointer.controller.trigger;
        pointer.grip_needs_release = pointer.controller.grip;
    }
}

service_frame_t service_runtime::get_frame_snapshot(chrono::steady_clock::time_point now) const
{
    if(tracking_suspended)
    {
        return {};
    }

    service_frame_t result;
    unordered_map<uint64_t, optional<pose_t>> pose_cache;
    pose_cache.reserve(surface_map.size());
    result.pointer_map = pointer_map;
    result.head = frame_map.at(HEAD_REFERENCE);

    if(calibrated && (now < world_marker_deadline))
    {
        result.world_origin_marker = world_origin;
    }

    for(auto id : window_list)
    {
        auto surface = surface_map.at(id);

        if(!surface->visible)
        {
            continue;
        }

        auto transform = get_center_pose(*surface, pose_cache);

        if(transform)
        {
            result.window_list.push_back(surface_frame_t{surface, *transform, get_physical_width(*surface)});
        }
    }

    for(auto &[hand, pointer] : result.pointer_map)
    {
        if(pointer.beam_target)
        {
            auto surface = get_surface_by_id(pointer.beam_target->window);

            if((!surface || !surface->visible) || !get_center_pose(*surface, pose_cache))
            {
                pointer.beam_target.reset();
            }
        }

        if(!pointer.capture || !pointer.capture_lock_position)
        {
            continue;
        }

        auto surface = get_surface_by_id(pointer.capture->window);

        if((!surface || !surface->visible) || !surface->enabled)
        {
            continue;
        }

        auto transform = get_center_pose(*surface, pose_cache);

        if(!transform)
        {
            continue;
        }

        auto project_axis = [](double position, double extent, const optional<surface_hit_t::anchor_t> &anchor)
        {
            return anchor ? clamp((extent * anchor->fraction) + anchor->offset, 0.0, nextafter(extent, 0.0)) : position;
        };

        double left = project_axis(pointer.capture->left, static_cast<double>(surface->width), pointer.capture->anchor_x);
        double top = project_axis(pointer.capture->top, static_cast<double>(surface->height), pointer.capture->anchor_y);
        vec3_t local = get_surface_local_point(*surface, get_physical_width(*surface), left, top);
        vec3_t delta = transform->transform_point(local) - pointer.origin;
        double distance = delta.get_length();

        if(!isfinite(distance) || (distance <= 0.0))
        {
            continue;
        }

        pointer.direction = delta * (1.0 / distance);
        pointer.capture->left = left;
        pointer.capture->top = top;
        pointer.capture->distance = distance;
        pointer.hover = pointer.capture;
    }

    return result;
}

void service_runtime::publish_tracking(uint64_t force_session)
{
    unordered_map<uint64_t, optional<pose_t>> pose_cache;
    pose_cache.reserve(surface_map.size());
    input->update();
    unordered_set<uint64_t> pointer_surface_set;

    for(const auto &[hand, pointer] : pointer_map)
    {
        if(pointer.capture)
        {
            pointer_surface_set.insert(pointer.capture->window);
        }

        if(pointer.hover)
        {
            pointer_surface_set.insert(pointer.hover->window);
        }
    }

    for(uint64_t id : pointer_surface_set)
    {
        auto surface = get_surface_by_id(id);

        if(surface && ((!surface->visible || !surface->enabled) || !get_center_pose(*surface, pose_cache)))
        {
            release_surface_pointer(id);
        }
    }

    unordered_set<uint64_t> recipient_set;
    unordered_set<uint64_t> hidden_session_set;
    auto now = chrono::steady_clock::now();

    if(force_session != 0u)
    {
        recipient_set.insert(force_session);
    }
    else
    {
        for(const auto &[session, message] : tracking_message_cache)
        {
            hidden_session_set.insert(session);
        }
    }

    for(auto id : window_list)
    {
        const auto &surface = *surface_map.at(id);

        if(((force_session == 0u) && surface.visible) || (surface.session == force_session))
        {
            recipient_set.insert(surface.session);
        }
        else if(!surface.visible && (force_session == 0u))
        {
            hidden_session_set.insert(surface.session);
        }
    }

    for(auto session : hidden_session_set)
    {
        if(!recipient_set.contains(session))
        {
            auto &next = hidden_tracking_next_map[session];

            if(now >= next)
            {
                recipient_set.insert(session);
                next = now + HIDDEN_TRACKING_INTERVAL;
            }
        }
    }

    if(recipient_set.empty())
    {
        return;
    }

    json snapshot{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::tracking)}, {get_common_key(common_key_t::world_origin), encode_pose(world_origin)}, {get_common_key(common_key_t::frame_map), json::object()}};

    for(const auto &[name, transform] : frame_map)
    {
        snapshot[get_common_key(common_key_t::frame_map)][convert_u32str_to_str(name)] = (!tracking_suspended && transform) ? encode_pose(*transform) : json(nullptr);
    }

    auto body = tracking_suspended ? nullopt : get_body_pose();
    snapshot[get_common_key(common_key_t::frame_map)][convert_u32str_to_str(BODY_REFERENCE)] = body ? encode_pose(*body) : json(nullptr);

    for(auto session : recipient_set)
    {
        auto current = snapshot;
        current[get_common_key(common_key_t::reference_map)] = json::object();

        if(auto owner = session_map.find(session); owner != session_map.end())
        {
            for(const auto &[local_id, id] : owner->second)
            {
                const auto &surface = *surface_map.at(id);
                auto anchor = tracking_suspended ? nullopt : resolve_pose(surface, pose_cache);
                auto &reference = current[get_common_key(common_key_t::reference_map)][to_string(local_id)];

                if(anchor)
                {
                    pose_t local{surface.position, quat_t::create_from_euler(surface.rotation)};
                    reference = encode_pose((*anchor) * local.get_inverse());
                }
            }
        }

        auto previous = tracking_message_cache.find(session);

        if(((previous == tracking_message_cache.end()) || (previous->second != current)) || (session == force_session))
        {
            send(session, current);
            tracking_message_cache.insert_or_assign(session, move(current));
        }
    }
}

void service_runtime::subscribe_tracking(uint64_t session)
{
    if(!tracking_message_cache.contains(session))
    {
        publish_tracking(session);
    }
}

void service_runtime::update_global_pointer(const u32string &hand, const controller_input_t &controller, chrono::system_clock::time_point now)
{
    auto &last = global_controller_map[hand];
    auto previous = last;
    last = controller;

    if(!broadcast_event)
    {
        return;
    }

    static constexpr pair<string_view, bool controller_input_t::*> BUTTON_LIST[]{{"trigger", &controller_input_t::trigger}, {"grip", &controller_input_t::grip}, {"joystick", &controller_input_t::joystick_pressed}, {"primary", &controller_input_t::primary}, {"secondary", &controller_input_t::secondary}};
    uint64_t timestamp = static_cast<uint64_t>(max(chrono::duration_cast<chrono::milliseconds>(now.time_since_epoch()).count(), int64_t{0}));

    for(const auto &[name, field] : BUTTON_LIST)
    {
        if((previous.*field) != (controller.*field))
        {
            auto type = (controller.*field) ? event_type_key_t::global_pointer_down : event_type_key_t::global_pointer_up;
            broadcast_event(json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(type)}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}, {get_common_key(common_key_t::button), name}, {get_common_key(common_key_t::timestamp_ms), timestamp}});
        }
    }
}

void service_runtime::handle_pointer_lost(const u32string &hand)
{
    auto &pointer = pointer_map.at(hand);
    auto target = pointer.capture ? pointer.capture : pointer.hover;

    if(target)
    {
        auto surface = get_surface_by_id(target->window);

        if(surface)
        {
            input->deliver_pointer(surface->id, json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::pointer)}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}, {get_common_key(common_key_t::window), surface->local_id}, {get_common_key(common_key_t::lost), true}});
        }
    }

    pointer = surface_pointer_t{};
}

void service_runtime::update_pointer(const u32string &hand, vec3_t origin, vec3_t direction, const controller_input_t &controller, quat_t rotation, optional<chrono::steady_clock::time_point> sampled)
{
    bool down = controller.trigger;
    bool grip_down = controller.grip;
    unordered_map<uint64_t, optional<pose_t>> pose_cache;
    unordered_map<uint64_t, bool> eligibility_cache;
    auto &pointer = pointer_map.at(hand);
    auto previous = pointer.capture ? pointer.capture : pointer.hover;
    pointer.origin = origin;
    pointer.direction = direction;
    pointer.rotation = rotation;

    if(!down)
    {
        pointer.needs_release = false;
    }

    if(!grip_down)
    {
        pointer.grip_needs_release = false;
    }

    optional<surface_hit_t> hit;
    optional<surface_hit_t> beam_target;

    if(pointer.capture)
    {
        auto surface = get_surface_by_id(pointer.capture->window);

        if(((surface && surface->visible) && surface->enabled) && is_eligible(*surface, hand, eligibility_cache))
        {
            hit = intersect(*surface, origin, direction, false, pose_cache);

            if(!hit)
            {
                hit = intersect(*surface, origin, direction, true, pose_cache);
            }

            if(!hit && get_world_pose(*surface))
            {
                hit = pointer.capture;
            }

            if(!hit)
            {
                pointer.capture.reset();
            }
        }
        else
        {
            pointer.capture.reset();
        }
    }

    if(!pointer.capture)
    {
        hit = find_pointer_hit(hand, origin, direction, pose_cache, eligibility_cache, &beam_target);
    }

    bool changed_target = previous && (!hit || (hit->window != previous->window));

    if(down && (!hit || (pointer.controller.trigger && changed_target)))
    {
        pointer.needs_release = true;
    }

    if(grip_down && (!hit || (pointer.controller.grip && changed_target)))
    {
        pointer.grip_needs_release = true;
    }

    if(changed_target)
    {
        auto surface = get_surface_by_id(previous->window);

        if(surface)
        {
            input->deliver_pointer(surface->id, json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::pointer)}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}, {get_common_key(common_key_t::window), surface->local_id}, {get_common_key(common_key_t::lost), true}});
        }
    }

    pointer.beam_target = hit ? optional<surface_hit_t>{} : beam_target;
    pointer.hover = hit;

    if(!hit)
    {
        pointer.previous = nullptr;
        pointer.filter.reset_pointer();
        pointer.pinned = false;
    }

    if(hit)
    {
        auto surface = surface_map.at(hit->window);
        auto transform = get_center_pose(*surface, pose_cache);
        int32_t wheel_step = 0;

        if(sampled && transform)
        {
            auto sample = pointer.filter.update_pointer(surface->id, {hit->left, hit->top}, down && !pointer.needs_release, controller.trigger_value, *sampled);
            bool anchored_capture = pointer.capture && (pointer.capture->anchor_x || pointer.capture->anchor_y);

            if(anchored_capture)
            {
                // The frame snapshot projects the locked handle. The SDK measures the raw controller motion.
                pointer.pinned = false;
            }
            else
            {
                hit->left = sample.position.left;
                hit->top = sample.position.top;
                vec3_t local = get_surface_local_point(*surface, get_physical_width(*surface), hit->left, hit->top);
                vec3_t point = transform->transform_point(local);
                vec3_t beam = point - origin;
                double beam_distance = beam.get_length();

                if((sample.pinned && down) && ((beam_distance > 0.0) && isfinite(beam_distance)))
                {
                    pointer.direction = beam * (1.0 / beam_distance);
                    pointer.hover = hit;
                    pointer.hover->distance = beam_distance;
                }

                if(sample.pinned)
                {
                    if(!pointer.pinned || changed_target)
                    {
                        pointer.pinned_origin = origin;
                        pointer.pinned_rotation = rotation;
                    }

                    origin = pointer.pinned_origin;
                    rotation = pointer.pinned_rotation;
                }

                pointer.pinned = sample.pinned && down;
                vec3_t ray = point - origin;
                double distance = ray.get_length();

                if((distance > 0.0) && isfinite(distance))
                {
                    direction = ray * (1.0 / distance);
                    hit->distance = distance;
                }
            }

            uint64_t wheel_target = ((down || grip_down) || pointer.capture) ? uint64_t{} : surface->id;
            wheel_step = pointer.filter.update_wheel(wheel_target, controller.joystick_y, *sampled);
        }

        json message{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::pointer)}, {get_common_key(common_key_t::window), surface->local_id}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}, {get_common_key(common_key_t::left), hit->left}, {get_common_key(common_key_t::top), hit->top}, {get_common_key(common_key_t::distance), hit->distance}, {get_common_key(common_key_t::trigger), down && !pointer.needs_release}, {get_common_key(common_key_t::origin), encode_vec3(origin)}, {get_common_key(common_key_t::direction), encode_vec3(direction)}, {get_common_key(common_key_t::rotation), encode_quat(rotation)}};
        message[get_common_key(common_key_t::grip)] = grip_down && !pointer.grip_needs_release;
        message[get_common_key(common_key_t::joystick)] = {{get_common_key(common_key_t::x), controller.joystick_x}, {get_common_key(common_key_t::y), controller.joystick_y}, {get_common_key(common_key_t::pressed), controller.joystick_pressed}};
        message[get_common_key(common_key_t::primary)] = controller.primary;
        message[get_common_key(common_key_t::secondary)] = controller.secondary;

        if(sampled)
        {
            message["scroll"] = 0;
        }

        if(transform)
        {
            message[get_common_key(common_key_t::world_position)] = encode_vec3(transform->position);
            message[get_common_key(common_key_t::world_rotation)] = encode_quat(transform->rotation);
        }

        bool trigger_pressed = (down && !pointer.controller.trigger) && !pointer.needs_release;
        bool grip_pressed = (grip_down && !pointer.controller.grip) && !pointer.grip_needs_release;

        if((trigger_pressed || grip_pressed) && !surface->auxiliary)
        {
            input->select_window(surface->id);
        }

        if((wheel_step != 0) || (message != pointer.previous))
        {
            pointer.previous = message;

            if(wheel_step != 0)
            {
                message["scroll"] = wheel_step;
            }

            input->deliver_pointer(surface->id, message);
        }
    }

    pointer.controller = controller;

    if(!down && !grip_down)
    {
        pointer.capture.reset();
    }

    if(!pointer.capture)
    {
        pointer.capture_lock_position = false;
    }
}

bool service_runtime::is_pointer_interacting(const u32string &hand, vec3_t origin, vec3_t direction) const
{
    const auto &pointer = pointer_map.at(hand);
    unordered_map<uint64_t, bool> eligibility_cache;

    if(pointer.capture)
    {
        auto surface = get_surface_by_id(pointer.capture->window);

        if(((surface && surface->visible) && surface->enabled) && (is_eligible(*surface, hand, eligibility_cache) && get_world_pose(*surface)))
        {
            return true;
        }
    }

    unordered_map<uint64_t, optional<pose_t>> pose_cache;
    return find_pointer_hit(hand, origin, direction, pose_cache, eligibility_cache, nullptr).has_value();
}

uint64_t service_runtime::get_current_window_id() const
{
    return input->get_current_window_id();
}

bool service_runtime::is_physical_mode() const
{
    return input->is_physical_mode();
}

void service_runtime::update_input()
{
    input->update();

    if(pointer_release_pending)
    {
        release_screen_pointer(pointer_window);
    }

    if((next_keyboard_release != chrono::steady_clock::time_point{}) && (chrono::steady_clock::now() >= next_keyboard_release))
    {
        release_screen_keyboard(keyboard_window);
    }
}

void service_runtime::set_physical_mode(bool enabled)
{
    input->set_physical_mode(enabled);
}

void service_runtime::switch_ime()
{
    input->switch_ime();
}

void service_runtime::switch_language()
{
    input->switch_language();
}

void service_runtime::select_window(uint64_t id)
{
    input->select_window(id);
}

void service_runtime::reset_keyboard_state()
{
    input->reset_keyboard_state();
}

void service_runtime::release_key_state(const u32string &key)
{
    input->release_key_state(key);
}

void service_runtime::handle_key_input(const u32string &key, bool shift, bool ctrl, const u32string &text, bool alt, bool meta)
{
    input->handle_key(key, true, shift, ctrl, text, alt, meta);
}

void service_runtime::handle_key_up(const u32string &key, bool shift, bool ctrl, bool alt, bool meta, bool alt_tap)
{
    input->handle_key(key, false, shift, ctrl, {}, alt, meta, alt_tap);
}

void service_runtime::report_render_error(const window_surface_t &surface, const exception &error)
{
    auto message = encode_error_payload(error);
    message[get_common_key(common_key_t::message_type)] = get_message_type_key(message_type_key_t::event);
    message[get_common_key(common_key_t::event_type)] = get_event_type_key(event_type_key_t::render_error);
    message[get_common_key(common_key_t::window)] = surface.local_id;
    send(surface.session, message);
}

void service_runtime::report_screen_state(const window_surface_t &surface, uint64_t screen_id, bool available, size_t width, size_t height, double capture_frame_rate, double render_frame_rate)
{
    json message = {{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::screen_state)}, {get_common_key(common_key_t::window), surface.local_id}, {get_common_key(common_key_t::screen_id), screen_id}, {get_common_key(common_key_t::available), available}, {get_common_key(common_key_t::width), width}, {get_common_key(common_key_t::height), height}};
    message[get_common_key(common_key_t::capture_frame_rate)] = capture_frame_rate;
    message[get_common_key(common_key_t::render_frame_rate)] = render_frame_rate;
    send(surface.session, message);
}