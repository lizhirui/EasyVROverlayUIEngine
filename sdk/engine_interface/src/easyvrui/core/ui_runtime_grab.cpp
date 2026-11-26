#include "ui_runtime.h"
#include "ui_runtime_state.h"
#include "control/window.h"
#include "common/text_encoding.h"
#include "geometry/pose.h"
#include "geometry/quat.h"
#include "geometry/vec3.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <unordered_map>

namespace easyvrui
{
    using namespace std;

    void ui_runtime::update_window_size(window &item, const capture_state_t &capture, const pose_t &reference, const vec3_t &point)
    {
        if(!capture.resize || !capture.rotation_handle)
        {
            return;
        }

        const auto &initial = *capture.resize;
        const auto &direction = window::ROTATION_HANDLE_DIRECTION_LIST[*capture.rotation_handle];
        double width = static_cast<double>(initial.rectangle.width);
        double height = static_cast<double>(initial.rectangle.height);
        double unit = capture.physical_width / static_cast<double>(initial.surface.width);
        auto delta = initial.anchor.rotation.get_inverse().rotate(reference.get_inverse().transform_point(point) - initial.point);

        if((unit <= 0.0) || (!isfinite(delta.x) || !isfinite(delta.y)))
        {
            return;
        }

        double scale = item.get_physical_scale();

        auto physical_length = [scale](uint64_t extent)
        {
            return (static_cast<double>(extent) / render_style::LOGICAL_PIXELS_PER_METER) * scale;
        };

        constexpr double FULL_ARC = 2.0 * numbers::pi_v<double>;
        const double MINIMUM_WIDTH = min(width, static_cast<double>(window::ROTATION_HANDLE_MINIMUM_SIZE));
        const double MINIMUM_HEIGHT = min(height, static_cast<double>(window::ROTATION_HANDLE_MINIMUM_SIZE));
        const double REPRESENTABLE_SIZE = nextafter(static_cast<double>(numeric_limits<uint64_t>::max()), 0.0);
        auto surface = item.get_surface_rectangle();
        uint64_t extra_width = surface.width - item.get_rect().width;
        uint64_t extra_height = surface.height - item.get_rect().height;
        double surface_limit = min(REPRESENTABLE_SIZE, (numeric_limits<double>::max() / scale) * render_style::LOGICAL_PIXELS_PER_METER);
        double width_limit = floor(surface_limit - static_cast<double>(extra_width));
        double height_limit = floor(surface_limit - static_cast<double>(extra_height));
        double curvature = item.get_curvature();

        if(curvature > 0.0)
        {
            double arc_limit = ((nextafter(FULL_ARC, 0.0) / curvature) / scale) * render_style::LOGICAL_PIXELS_PER_METER;
            width_limit = floor(min(width_limit, arc_limit - static_cast<double>(extra_width)));

            while((width_limit >= MINIMUM_WIDTH) && ((curvature * physical_length(static_cast<uint64_t>(width_limit) + extra_width)) >= FULL_ARC))
            {
                width_limit = floor(nextafter(width_limit, 0.0));
            }
        }

        if((width_limit < MINIMUM_WIDTH) || (height_limit < MINIMUM_HEIGHT))
        {
            return;
        }

        double next_width = width;
        double next_height = height;

        if((direction.x != 0.0) && (direction.y != 0.0))
        {
            double diagonal = hypot(width, height);
            double projection = (delta.x * ((direction.x * width) / diagonal)) + (delta.y * ((direction.y * height) / diagonal));
            double minimum_factor = max(MINIMUM_WIDTH / width, MINIMUM_HEIGHT / height);
            double maximum_factor = min(width_limit / width, height_limit / height);

            if(maximum_factor < minimum_factor)
            {
                return;
            }

            double factor = clamp(1.0 + ((projection / diagonal) / unit), minimum_factor, maximum_factor);
            next_width = width * factor;
            next_height = height * factor;
        }
        else
        {
            next_width += (direction.x * delta.x) / unit;
            next_height += (direction.y * delta.y) / unit;
        }

        auto requested_width = static_cast<uint64_t>(clamp(round(next_width), MINIMUM_WIDTH, width_limit));
        auto requested_height = static_cast<uint64_t>(clamp(round(next_height), MINIMUM_HEIGHT, height_limit));

        if(!isfinite(physical_length(requested_height + extra_height)) || !isfinite(physical_length(requested_width + extra_width)))
        {
            return;
        }

        auto previous_position = item.get_position();
        item.set_size(requested_width, requested_height);

        if((item.get_closed() || item.get_disposed()) || ((item.get_position() != previous_position) || (item.get_physical_scale() != scale)))
        {
            return;
        }

        auto fixed_point = [&direction](double extent_x, double extent_y, double bend)
        {
            double horizontal = (-direction.x * extent_x) * 0.5;
            double vertical = (-(1.0 + direction.y) * extent_y) * 0.5;

            if(bend == 0.0)
            {
                return vec3_t{(extent_x * 0.5) + horizontal, vertical, 0.0};
            }

            double angle = bend * horizontal;
            double half_sine = sin(angle * 0.5);
            return vec3_t{(extent_x * 0.5) + (sin(angle) / bend), vertical, ((2.0 * half_sine) * half_sine) / bend};
        };

        // The window transform starts at the top-left of the planar bounds.
        // Match the point on the opposite edge of the actual curved surface.
        auto previous = fixed_point(capture.physical_width, static_cast<double>(initial.surface.height) * unit, capture.curvature);
        auto current = fixed_point(item.get_physical_width(), item.get_physical_height(), item.get_curvature());
        auto position = initial.anchor.position + initial.anchor.rotation.rotate(previous - current);

        if((isfinite(position.x) && isfinite(position.y)) && isfinite(position.z))
        {
            item.set_position(position);
        }
    }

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
        vec3_t offset{item.get_physical_width() * 0.5, -item.get_physical_height() * 0.5, 0.0};
        auto found = state->window_rotation_map.find(id);

        if(found == state->window_rotation_map.end())
        {
            auto orientation = item.orientation;
            auto axis = item.get_rotation_axis(*left.capture->rotation_handle, *right.capture->rotation_handle);
            auto span = (reference->rotation * orientation).get_inverse().rotate(second - first);
            auto phase = calculate_window_rotation_phase(span, axis);
            state->window_rotation_map.emplace(id, implementation::window_rotation_state_t{orientation, axis, item.get_position() + orientation.rotate(offset), 0.0, phase});
            notify_changed(item);
            emit_event(item, control_input_type_t::none, item.on_move_start, {{"pointer", convert_u32str_to_str(hand)}});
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

        double delta = remainder((*phase) - (*rotation.phase), numbers::pi * 2.0);

        if(abs(delta) <= numeric_limits<double>::epsilon())
        {
            return;
        }

        rotation.phase = phase;
        rotation.angle = remainder(rotation.angle + delta, numbers::pi * 2.0);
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
        emit_event(item, control_input_type_t::none, item.on_move_end, {{"pointer", convert_u32str_to_str(hand)}, {"cancelled", cancelled}, {"captured", true}});
    }
}