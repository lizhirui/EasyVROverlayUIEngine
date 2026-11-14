#include "drawing_buffer.h"
#include "drawing_path.h"
#include "easyvr/common/drawing_validation.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include <array>
#include <utility>
#include <cstdint>
#include <string>
#include <string_view>

using namespace std;
using nlohmann::json;

json drawing_buffer::encode_rectangle(double left, double top, double width, double height)
{
    easyvr::validate_drawing_rectangle(left, top, width, height);
    return {{"left", left}, {"top", top}, {"width", width}, {"height", height}};
}

json drawing_buffer::encode_ellipse(double center_x, double center_y, double radius_x, double radius_y)
{
    easyvr::validate_drawing_radius_pair(radius_x, radius_y);
    easyvr::validate_drawing_coordinate_list(array<double, 6u>{center_x, center_y, center_x - radius_x, center_x + radius_x, center_y - radius_y, center_y + radius_y});
    return {{"center_x", center_x}, {"center_y", center_y}, {"radius_x", radius_x}, {"radius_y", radius_y}};
}

json drawing_buffer::encode_path(const drawing_path &path)
{
    json segment_list = json::array();
    segment_list.get_ref<json::array_t &>().reserve(path.get_segment_list().size());

    for(const auto &segment : path.get_segment_list())
    {
        const auto &value_list = segment.value_list;

        switch(segment.operation)
        {
            case drawing_path_operation_t::move:
            {
                segment_list.push_back({{"type", "move"}, {"x", value_list[0u]}, {"y", value_list[1u]}});
                break;
            }

            case drawing_path_operation_t::line:
            {
                segment_list.push_back({{"type", "line"}, {"x", value_list[0u]}, {"y", value_list[1u]}});
                break;
            }

            case drawing_path_operation_t::quadratic:
            {
                segment_list.push_back({{"type", "quadratic"}, {"control_x", value_list[0u]}, {"control_y", value_list[1u]}, {"x", value_list[2u]}, {"y", value_list[3u]}});
                break;
            }

            case drawing_path_operation_t::cubic:
            {
                segment_list.push_back({{"type", "cubic"}, {"control_x1", value_list[0u]}, {"control_y1", value_list[1u]}, {"control_x2", value_list[2u]}, {"control_y2", value_list[3u]}, {"x", value_list[4u]}, {"y", value_list[5u]}});
                break;
            }

            case drawing_path_operation_t::arc:
            {
                segment_list.push_back({{"type", "arc"}, {"x", value_list[0u]}, {"y", value_list[1u]}, {"radius_x", value_list[2u]}, {"radius_y", value_list[3u]}, {"rotation", value_list[4u]}, {"clockwise", segment.clockwise}, {"large_arc", segment.large_arc}});
                break;
            }

            case drawing_path_operation_t::close:
            {
                segment_list.push_back({{"type", "close"}});
                break;
            }

            default:
            {
                easyvr::fail(easyvr::error_key_t::invalid_drawing_path);
            }
        }
    }

    return {{"fill_rule", (path.get_fill_rule() == drawing_fill_rule_t::even_odd) ? "even_odd" : "non_zero"}, {"segment_list", move(segment_list)}};
}

drawing_buffer::drawing_buffer() = default;

void drawing_buffer::clear()
{
    command_list.clear();
    clip_count = 0u;
}

const json &drawing_buffer::get_command_list() const
{
    easyvr::REQUIRE(clip_count == 0u, easyvr::error_key_t::invalid_drawing_path);
    return command_list;
}

void drawing_buffer::fill(double left, double top, double width, double height, uint32_t color)
{
    command_list.push_back({{"type", "fill_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"color", color}});
}

void drawing_buffer::outline(double left, double top, double width, double height, uint32_t color, double thickness)
{
    easyvr::validate_drawing_thickness(thickness);
    command_list.push_back({{"type", "outline_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness)
{
    easyvr::validate_drawing_coordinate_list(array<double, 4u>{x1, y1, x2, y2});
    easyvr::validate_drawing_thickness(thickness);
    command_list.push_back({{"type", "draw_line"}, {"x1", x1}, {"y1", y1}, {"x2", x2}, {"y2", y2}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::draw_text(string_view text, string_view family, uint64_t size, bool bold, bool italic, double left, double top, double width, double height, uint32_t color, bool center)
{
    easyvr::REQUIRE(!family.empty() && (family.find('\0') == string_view::npos), easyvr::error_key_t::font_family_invalid);
    easyvr::REQUIRE(size > 0u, easyvr::error_key_t::font_size_invalid);
    easyvr::convert_str_to_u32str(string(family));
    easyvr::convert_str_to_u32str(string(text));
    command_list.push_back({{"type", "draw_text"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"text", text}, {"font", {{"family", family}, {"size", size}, {"bold", bold}, {"italic", italic}}}, {"color", color}, {"center", center}});
}

void drawing_buffer::push_clip(double left, double top, double width, double height)
{
    command_list.push_back({{"type", "push_clip"}, {"rectangle", encode_rectangle(left, top, width, height)}});
    clip_count++;
}

void drawing_buffer::pop_clip()
{
    easyvr::REQUIRE(clip_count > 0u, easyvr::error_key_t::invalid_drawing_path);
    command_list.push_back({{"type", "pop_clip"}});
    clip_count--;
}

void drawing_buffer::fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color)
{
    command_list.push_back({{"type", "fill_ellipse"}, {"ellipse", encode_ellipse(center_x, center_y, radius_x, radius_y)}, {"color", color}});
}

void drawing_buffer::outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness)
{
    easyvr::validate_drawing_thickness(thickness);
    command_list.push_back({{"type", "outline_ellipse"}, {"ellipse", encode_ellipse(center_x, center_y, radius_x, radius_y)}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::fill_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color)
{
    easyvr::validate_drawing_radius_pair(radius_x, radius_y);
    command_list.push_back({{"type", "fill_rounded_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"radius_x", radius_x}, {"radius_y", radius_y}, {"color", color}});
}

void drawing_buffer::outline_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color, double thickness)
{
    easyvr::validate_drawing_radius_pair(radius_x, radius_y);
    easyvr::validate_drawing_thickness(thickness);
    command_list.push_back({{"type", "outline_rounded_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"radius_x", radius_x}, {"radius_y", radius_y}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::draw_image(double left, double top, double width, double height, uint64_t image_width, uint64_t image_height, span<const uint8_t> pixel_data, double opacity)
{
    easyvr::validate_drawing_opacity(opacity);
    easyvr::validate_drawing_image(image_width, image_height, pixel_data.size());
    command_list.push_back({{"type", "draw_image"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"image_width", image_width}, {"image_height", image_height}, {"pixel_data", easyvr::encode_base64(pixel_data)}, {"opacity", opacity}});
}

void drawing_buffer::draw_screen(double left, double top, double width, double height, uint64_t screen_id)
{
    command_list.push_back({{"type", "draw_screen"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"screen_id", screen_id}});
}

void drawing_buffer::fill_path(const drawing_path &path, uint32_t color)
{
    command_list.push_back({{"type", "fill_path"}, {"path", encode_path(path)}, {"color", color}});
}

void drawing_buffer::outline_path(const drawing_path &path, uint32_t color, double thickness)
{
    easyvr::validate_drawing_thickness(thickness);
    command_list.push_back({{"type", "outline_path"}, {"path", encode_path(path)}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::fill_circle(double center_x, double center_y, double radius, uint32_t color)
{
    fill_ellipse(center_x, center_y, radius, radius, color);
}

void drawing_buffer::draw_circle(double center_x, double center_y, double radius, uint32_t color, double thickness)
{
    outline_ellipse(center_x, center_y, radius, radius, color, thickness);
}