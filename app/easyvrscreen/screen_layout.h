#pragma once

#include "driver/display/display_monitor.h"
#include "easyvrui/geometry/pose.h"
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct screen_window_pose_t
{
    // The position is the SDK window's top-left anchor.
    easyvrui::vec3_t position;
    easyvrui::vec3_t rotation;
    double physical_scale = 0.0;
    double curvature = 0.0;
};

struct screen_surface_size_t
{
    uint64_t width = 0u;
    uint64_t height = 0u;
};

// Toolbar placement takes the screen center and returns the toolbar center.

class screen_layout
{
    public:
        static screen_surface_size_t get_window_size(uint64_t monitor_width, uint64_t monitor_height);
        static std::map<std::u32string, screen_window_pose_t> get_default_pose_map(const std::vector<display_monitor_t> &monitor_list);
        static easyvrui::pose_t get_toolbar_pose(const easyvrui::vec3_t &screen_position, const easyvrui::vec3_t &screen_rotation, double screen_physical_scale, uint64_t screen_pixel_height, uint64_t toolbar_pixel_height, double toolbar_physical_scale);
        static std::optional<double> get_surface_hit_fraction(const easyvrui::pose_t &surface, double width, double height, double curvature, const easyvrui::vec3_t &origin, const easyvrui::vec3_t &destination);
};