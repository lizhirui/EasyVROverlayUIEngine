#include "screen_layout.h"
#include "easyvrui/render/render_style.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace easyvrui;
using namespace std;

screen_surface_size_t screen_layout::get_window_size(uint64_t monitor_width, uint64_t monitor_height)
{
    static constexpr uint64_t MAX_WINDOW_EDGE = 8192u;

    if((monitor_width == 0u) || (monitor_height == 0u))
    {
        return {};
    }

    uint64_t longest_edge = max(monitor_width, monitor_height);

    if(longest_edge <= MAX_WINDOW_EDGE)
    {
        return {monitor_width, monitor_height};
    }

    double ratio = static_cast<double>(MAX_WINDOW_EDGE) / static_cast<double>(longest_edge);
    auto width = static_cast<uint64_t>(round(static_cast<double>(monitor_width) * ratio));
    auto height = static_cast<uint64_t>(round(static_cast<double>(monitor_height) * ratio));
    return {max(uint64_t{1u}, width), max(uint64_t{1u}, height)};
}

map<u32string, screen_window_pose_t> screen_layout::get_default_pose_map(const vector<display_monitor_t> &monitor_list)
{
    static constexpr double ARC_RADIUS = 1.0;
    // The reference display's longer edge is comfortable at approximately one meter.
    static constexpr double REFERENCE_EDGE_METER = 0.984;
    static constexpr double DEFAULT_CURVATURE = 0.5;
    static constexpr double DEGREE_PER_RADIAN = 180.0 / numbers::pi;
    // Compress large desktop layouts to keep screen centers in front of the viewer.
    static constexpr double MAX_YAW = 70.0 / DEGREE_PER_RADIAN;
    static constexpr double MAX_PITCH = 55.0 / DEGREE_PER_RADIAN;
    static constexpr double SCREEN_GAP = 0.012;
    static constexpr double MAX_GAP_RATIO = 0.05;
    // The screen window's resize and rotation frame adds 20 logical pixels at each edge.
    static constexpr uint64_t SCREEN_FRAME_EXTENT = 40u;

    auto is_valid = [](const display_monitor_t &monitor)
    {
        return (monitor.width != 0u) && (monitor.height != 0u);
    };

    auto reference = ranges::find_if(monitor_list, [&](const display_monitor_t &monitor)
    {
        return monitor.primary && is_valid(monitor);
    });

    if(reference == monitor_list.end())
    {
        reference = ranges::find_if(monitor_list, is_valid);
    }

    if(reference == monitor_list.end())
    {
        return {};
    }

    double reference_left = static_cast<double>(reference->left);
    double reference_top = static_cast<double>(reference->top);
    double reference_half_width = static_cast<double>(reference->width) * 0.5;
    double reference_half_height = static_cast<double>(reference->height) * 0.5;

    auto get_offset = [=](const display_monitor_t &monitor)
    {
        double horizontal = (static_cast<double>(monitor.left) - reference_left) + ((static_cast<double>(monitor.width) * 0.5) - reference_half_width);
        double vertical = (reference_top - static_cast<double>(monitor.top)) + (reference_half_height - (static_cast<double>(monitor.height) * 0.5));
        return vec3_t{horizontal, vertical, 0.0};
    };

    double meter_per_pixel = REFERENCE_EDGE_METER / static_cast<double>(max(reference->width, reference->height));

    for(const auto &monitor : monitor_list)
    {
        if(is_valid(monitor))
        {
            auto offset = get_offset(monitor);
            double limit = max(abs(offset.x) / MAX_YAW, abs(offset.y) / MAX_PITCH);

            if(limit > 0.0)
            {
                meter_per_pixel = min(meter_per_pixel, ARC_RADIUS / limit);
            }
        }
    }

    map<u32string, screen_window_pose_t> pose_map;

    for(const auto &monitor : monitor_list)
    {
        auto size = get_window_size(monitor.width, monitor.height);

        if(size.width == 0u)
        {
            continue;
        }

        double width = static_cast<double>(monitor.width);
        double height = static_cast<double>(monitor.height);
        auto offset = get_offset(monitor);
        double yaw = (offset.x * meter_per_pixel) / ARC_RADIUS;
        double pitch = (offset.y * meter_per_pixel) / ARC_RADIUS;
        double gap_ratio = min(SCREEN_GAP / (min(width, height) * meter_per_pixel), MAX_GAP_RATIO);
        double surface_width = static_cast<double>(size.width + SCREEN_FRAME_EXTENT);
        double surface_height = static_cast<double>(size.height + SCREEN_FRAME_EXTENT);
        double surface_meter_per_pixel = (min(width / surface_width, height / surface_height) * meter_per_pixel) * (1.0 - gap_ratio);
        double horizontal_radius = ARC_RADIUS * cos(pitch);
        double half_sector = ((width * meter_per_pixel) / ARC_RADIUS) * 0.5;
        double sector_sine = sin(min(half_sector, numbers::pi * 0.5));
        double projected_extent = surface_width + (surface_height * (abs(sin(pitch)) * sector_sine));
        double sector_scale = (2.0 * (horizontal_radius * sector_sine)) / projected_extent;
        // Bound the yaw sector at the row nearest the viewer.
        surface_meter_per_pixel = min(surface_meter_per_pixel, sector_scale * (1.0 - gap_ratio));
        double physical_scale = surface_meter_per_pixel * render_style::LOGICAL_PIXELS_PER_METER;
        double physical_width = surface_width * surface_meter_per_pixel;
        double physical_height = surface_height * surface_meter_per_pixel;
        vec3_t center{sin(yaw) * horizontal_radius, sin(pitch) * ARC_RADIUS, -cos(yaw) * horizontal_radius};
        vec3_t rotation{pitch * DEGREE_PER_RADIAN, -yaw * DEGREE_PER_RADIAN, 0.0};
        auto direction = quat_t::create_from_euler(rotation);
        auto anchor = center + direction.rotate({physical_width * -0.5, physical_height * 0.5, 0.0});
        pose_map.emplace(monitor.monitor_key, screen_window_pose_t{anchor, rotation, physical_scale, DEFAULT_CURVATURE});
    }

    return pose_map;
}

pose_t screen_layout::get_toolbar_pose(const vec3_t &screen_position, const vec3_t &screen_rotation, double screen_physical_scale, uint64_t screen_pixel_height, uint64_t toolbar_pixel_height, double toolbar_physical_scale)
{
    double screen_height = (static_cast<double>(screen_pixel_height) / render_style::LOGICAL_PIXELS_PER_METER) * screen_physical_scale;
    double toolbar_height = (static_cast<double>(toolbar_pixel_height) / render_style::LOGICAL_PIXELS_PER_METER) * toolbar_physical_scale;
    auto rotation = quat_t::create_from_euler(screen_rotation);
    auto offset = rotation.rotate({0.0, (screen_height + toolbar_height) * 0.5, 0.0});
    return {screen_position + offset, rotation};
}

optional<double> screen_layout::get_surface_hit_fraction(const pose_t &surface, double width, double height, double curvature, const vec3_t &origin, const vec3_t &destination)
{
    auto inverse = surface.get_inverse();
    auto start = inverse.transform_point(origin);
    auto ray = inverse.rotation.rotate(destination - origin);
    array<double, 2u> fraction_list{};

    if(curvature == 0.0)
    {
        if(ray.z == 0.0)
        {
            return {};
        }

        fraction_list.fill(-start.z / ray.z);
    }
    else
    {
        double a = curvature * ((ray.x * ray.x) + (ray.z * ray.z));
        double b = 2.0 * ((curvature * ((start.x * ray.x) + (start.z * ray.z))) - ray.z);
        double c = (curvature * ((start.x * start.x) + (start.z * start.z))) - (2.0 * start.z);
        double discriminant = (b * b) - ((4.0 * a) * c);

        if((a == 0.0) || (discriminant < 0.0))
        {
            return {};
        }

        double q = -0.5 * (b + copysign(sqrt(discriminant), b));
        fraction_list[0u] = (q == 0.0) ? (-b / (2.0 * a)) : (q / a);
        fraction_list[1u] = (q == 0.0) ? fraction_list[0u] : (c / q);
    }

    ranges::sort(fraction_list);

    for(double fraction : fraction_list)
    {
        if((fraction <= 0.0) || (fraction > 1.0))
        {
            continue;
        }

        auto point = start + (ray * fraction);
        double horizontal = (curvature == 0.0) ? point.x : (atan2(curvature * point.x, 1.0 - (curvature * point.z)) / curvature);

        if((abs(horizontal) <= (width * 0.5)) && (abs(point.y) <= (height * 0.5)))
        {
            return fraction;
        }
    }

    return {};
}