#include "ui_runtime.h"
#include "ui_runtime_state.h"
#include "control/window.h"
#include "common/text_encoding.h"
#include "geometry/pose.h"
#include "geometry/quat.h"
#include "geometry/vec3.h"
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <unordered_map>

namespace easyvr
{
    using namespace std;

    void ui_runtime::rebase_window_grab(window &item, const u32string &hand)
    {
        auto anchor = get_anchor(item);

        if(!anchor)
        {
            return;
        }

        auto &pointer = pointer_map.at(hand);
        pointer.capture->grip = pose_t{pointer.origin, pointer.rotation}.get_inverse() * (*anchor);
    }

    void ui_runtime::update_window_grab(window &item, const u32string &hand)
    {
        auto reference = get_reference(item);

        if(!reference)
        {
            return;
        }

        const auto &pointer = pointer_map.at(hand);
        change_transform(item, reference->get_inverse() * (pose_t{pointer.origin, pointer.rotation} * pointer.capture->grip), U"drag");
    }

    optional<double> ui_runtime::calculate_window_rotation_phase(vec3_t span, vec3_t axis)
    {
        double horizontal = (axis.z != 0.0) ? span.x : span.calculate_dot_product({axis.y, -axis.x, 0.0});
        double vertical = (axis.z != 0.0) ? span.y : -span.z;

        if(!isfinite(horizontal) || !isfinite(vertical))
        {
            return nullopt;
        }

        if(hypot(horizontal, vertical) < ROTATION_HANDLE_MINIMUM_SEPARATION)
        {
            return nullopt;
        }

        return atan2(vertical, horizontal);
    }

    void ui_runtime::update_window_rotation(window &item, const u32string &hand)
    {
        const auto &left = pointer_map.at(LEFT_HAND_NAME);
        const auto &right = pointer_map.at(RIGHT_HAND_NAME);
        uint64_t id = get_id(item);

        if((!left.capture || !right.capture) || ((left.capture->window != id) || (right.capture->window != id)))
        {
            return;
        }

        if((left.capture->target != interaction_target_t::rotate) || (right.capture->target != interaction_target_t::rotate))
        {
            return;
        }

        if((!left.capture->rotation_handle || !right.capture->rotation_handle) || (left.capture->rotation_handle == right.capture->rotation_handle))
        {
            return;
        }

        auto reference = get_reference(item);

        if(!reference)
        {
            return;
        }

        vec3_t first = left.origin + (left.direction * left.capture->distance);
        vec3_t second = right.origin + (right.direction * right.capture->distance);
        vec3_t offset{item.get_physical_scale() * 0.5, -item.get_physical_height() * 0.5, 0.0};
        auto found = state->window_rotation_map.find(id);

        if(found == state->window_rotation_map.end())
        {
            auto orientation = item.orientation;
            auto axis = item.get_rotation_axis(*left.capture->rotation_handle, *right.capture->rotation_handle);
            auto span = (reference->rotation * orientation).get_inverse().rotate(second - first);
            auto phase = calculate_window_rotation_phase(span, axis);
            state->window_rotation_map.emplace(id, implementation::window_rotation_state_t{orientation, axis, item.get_position() + orientation.rotate(offset), 0.0, phase});
            notify_changed(item);
            emit_event(item, U"move_start", item.on_move_start, {{"pointer", convert_u32str_to_str(hand)}});
            return;
        }

        auto &rotation = found->second;
        auto span = (reference->rotation * rotation.orientation).get_inverse().rotate(second - first);
        auto phase = calculate_window_rotation_phase(span, rotation.axis);

        if(!phase)
        {
            rotation.phase.reset();
            return;
        }

        if(!rotation.phase)
        {
            rotation.phase = phase;
            return;
        }

        rotation.angle = remainder(rotation.angle + remainder((*phase) - (*rotation.phase), numbers::pi * 2.0), numbers::pi * 2.0);
        rotation.phase = phase;
        double half_angle = rotation.angle * 0.5;
        vec3_t vector = rotation.axis * sin(half_angle);
        auto orientation = (rotation.orientation * quat_t{vector.x, vector.y, vector.z, cos(half_angle)}).get_normalized();
        change_transform(item, pose_t{rotation.center - orientation.rotate(offset), orientation}, U"rotate");
    }

    void ui_runtime::finish_window_rotation(window &item, const u32string &hand, bool cancelled)
    {
        if(state->window_rotation_map.erase(get_id(item)) == 0u)
        {
            return;
        }

        notify_changed(item);
        emit_event(item, U"move_end", item.on_move_end, {{"pointer", convert_u32str_to_str(hand)}, {"cancelled", cancelled}, {"captured", true}});
    }
}