#include "drawing_reader.h"
#include "command/fill_ellipse_command.h"
#include "command/outline_ellipse_command.h"
#include "command/fill_rounded_rectangle_command.h"
#include "command/outline_rounded_rectangle_command.h"
#include "command/draw_image_command.h"
#include "command/draw_screen_command.h"
#include "command/fill_path_command.h"
#include "command/outline_path_command.h"
#include "command/draw_line_command.h"
#include "command/draw_text_command.h"
#include "command/draw_rich_text_command.h"
#include "command/fill_rectangle_command.h"
#include "command/outline_rectangle_command.h"
#include "command/pop_clip_command.h"
#include "command/push_clip_command.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <magic_enum/magic_enum.hpp>
#include <cmath>
#include <limits>
#include <memory>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

using namespace std;

const json &drawing_reader::get_field(const json &value, string_view field)
{
    REQUIRE(value.is_object(), error_key_t::object_required, string(field));
    auto entry = value.find(field);
    REQUIRE(entry != value.end(), error_key_t::drawing_field_required, string(field));
    return *entry;
}

const string &drawing_reader::read_text(const json &value, string_view field)
{
    const auto &entry = get_field(value, field);
    REQUIRE(entry.is_string(), error_key_t::string_required, string(field));
    return entry.get_ref<const string &>();
}

bool drawing_reader::read_boolean(const json &value, string_view field)
{
    const auto &entry = get_field(value, field);
    REQUIRE(entry.is_boolean(), error_key_t::drawing_boolean_required, string(field));
    return entry.get<bool>();
}

double drawing_reader::read_coordinate(const json &value, string_view field)
{
    return read_number(get_field(value, field), field);
}

double drawing_reader::read_radius(const json &value, string_view field)
{
    double radius = read_coordinate(value, field);
    REQUIRE(radius >= 0.0, error_key_t::invalid_drawing_radius);
    return radius;
}

double drawing_reader::read_thickness(const json &value)
{
    double thickness = read_coordinate(value, "thickness");
    REQUIRE(thickness > 0.0, error_key_t::drawing_thickness_invalid);
    return thickness;
}

uint32_t drawing_reader::read_color(const json &value, string_view field)
{
    uint64_t color = read_unsigned(get_field(value, field), field);
    REQUIRE(color <= static_cast<uint64_t>(numeric_limits<uint32_t>::max()), error_key_t::unsigned_integer_required, string(field));
    return static_cast<uint32_t>(color);
}

drawing_rectangle_t drawing_reader::read_rectangle(const json &value)
{
    drawing_rectangle_t rectangle{read_coordinate(value, "left"), read_coordinate(value, "top"), read_coordinate(value, "width"), read_coordinate(value, "height")};
    REQUIRE((rectangle.width >= 0.0) && (rectangle.height >= 0.0), error_key_t::positive_rect_required);
    REQUIRE(isfinite(rectangle.left + rectangle.width) && isfinite(rectangle.top + rectangle.height), error_key_t::finite_number_required);
    return rectangle;
}

drawing_ellipse_t drawing_reader::read_ellipse(const json &value)
{
    drawing_ellipse_t ellipse{read_coordinate(value, "center_x"), read_coordinate(value, "center_y"), read_radius(value, "radius_x"), read_radius(value, "radius_y")};
    REQUIRE((isfinite(ellipse.center_x - ellipse.radius_x) && isfinite(ellipse.center_x + ellipse.radius_x)) && (isfinite(ellipse.center_y - ellipse.radius_y) && isfinite(ellipse.center_y + ellipse.radius_y)), error_key_t::finite_number_required);
    return ellipse;
}

font_t drawing_reader::read_font(const json &value)
{
    font_t font;
    font.family = convert_str_to_u32str(read_text(value, "family"));
    font.size = read_unsigned(get_field(value, "size"), "font.size");
    font.bold = read_boolean(value, "bold");
    font.italic = read_boolean(value, "italic");
    font.underline = value.contains("underline") && read_boolean(value, "underline");
    font.strikethrough = value.contains("strikethrough") && read_boolean(value, "strikethrough");
    REQUIRE(!font.family.empty() && (font.family.find(U'\0') == u32string::npos), error_key_t::font_family_invalid);
    REQUIRE(font.size > 0u, error_key_t::font_size_invalid);
    return font;
}

vector<rich_text_t> drawing_reader::read_rich_text_list(const json &value)
{
    REQUIRE(value.is_array(), error_key_t::array_required);
    vector<rich_text_t> result;
    result.reserve(value.size());

    for(const auto &entry : value)
    {
        rich_text_t run;
        run.text = convert_str_to_u32str(read_text(entry, "text"));

        if(entry.contains("foreground_color"))
        {
            run.foreground_color = read_color(entry, "foreground_color");
        }

        if(entry.contains("background_color"))
        {
            run.background_color = read_color(entry, "background_color");
        }

        if(entry.contains("font"))
        {
            const auto &face = get_field(entry, "font");
            REQUIRE(face.is_object(), error_key_t::object_required);
            auto read_flag = [&face](string_view name) -> optional<bool>
            {
                auto found = face.find(name);
                return (found == face.end()) ? optional<bool>{} : optional<bool>{read_boolean(face, name)};
            };

            run.font.bold = read_flag("bold");
            run.font.italic = read_flag("italic");
            run.font.underline = read_flag("underline");
            run.font.strikethrough = read_flag("strikethrough");

            if(face.contains("family"))
            {
                auto family = convert_str_to_u32str(read_text(face, "family"));
                REQUIRE(!family.empty() && (family.find(U'\0') == u32string::npos), error_key_t::font_family_invalid);
                run.font.family = move(family);
            }

            if(face.contains("size"))
            {
                uint64_t size = read_unsigned(get_field(face, "size"), "font.size");
                REQUIRE(size > 0u, error_key_t::font_size_invalid);
                run.font.size = size;
            }
        }

        result.push_back(move(run));
    }

    return result;
}

drawing_path_t drawing_reader::read_path(const json &value)
{
    drawing_path_t path;
    auto fill_rule = magic_enum::enum_cast<drawing_path_t::fill_rule_t>(read_text(value, "fill_rule"));
    REQUIRE(fill_rule.has_value(), error_key_t::invalid_drawing_path);
    path.fill_rule = *fill_rule;
    const auto &segment_list = get_field(value, "segment_list");
    REQUIRE(segment_list.is_array(), error_key_t::array_required);
    path.segment_list.reserve(segment_list.size());
    bool figure_open = false;

    for(const auto &segment_value : segment_list)
    {
        auto type = magic_enum::enum_cast<drawing_path_t::operation_t>(read_text(segment_value, "type"));
        drawing_path_t::segment_t segment;
        REQUIRE((type == drawing_path_t::operation_t::move) || figure_open, error_key_t::invalid_drawing_path);

        if((type == drawing_path_t::operation_t::move) || (type == drawing_path_t::operation_t::line))
        {
            segment.operation = (type == drawing_path_t::operation_t::move) ? drawing_path_t::operation_t::move : drawing_path_t::operation_t::line;
            segment.value_list = {read_coordinate(segment_value, "x"), read_coordinate(segment_value, "y")};
            figure_open = true;
        }
        else if(type == drawing_path_t::operation_t::quadratic)
        {
            segment.operation = drawing_path_t::operation_t::quadratic;
            segment.value_list = {read_coordinate(segment_value, "control_x"), read_coordinate(segment_value, "control_y"), read_coordinate(segment_value, "x"), read_coordinate(segment_value, "y")};
        }
        else if(type == drawing_path_t::operation_t::cubic)
        {
            segment.operation = drawing_path_t::operation_t::cubic;
            segment.value_list = {read_coordinate(segment_value, "control_x1"), read_coordinate(segment_value, "control_y1"), read_coordinate(segment_value, "control_x2"), read_coordinate(segment_value, "control_y2"), read_coordinate(segment_value, "x"), read_coordinate(segment_value, "y")};
        }
        else if(type == drawing_path_t::operation_t::arc)
        {
            segment.operation = drawing_path_t::operation_t::arc;
            segment.value_list = {read_coordinate(segment_value, "x"), read_coordinate(segment_value, "y"), read_radius(segment_value, "radius_x"), read_radius(segment_value, "radius_y"), read_coordinate(segment_value, "rotation")};
            segment.clockwise = read_boolean(segment_value, "clockwise");
            segment.large_arc = read_boolean(segment_value, "large_arc");
        }
        else if(type == drawing_path_t::operation_t::close)
        {
            segment.operation = drawing_path_t::operation_t::close;
            figure_open = false;
        }
        else
        {
            fail(error_key_t::invalid_drawing_path);
        }

        path.segment_list.push_back(move(segment));
    }

    return path;
}

drawing_command_list drawing_reader::decode(const json &command_list)
{
    REQUIRE(command_list.is_array(), error_key_t::array_required);
    drawing_command_list result;
    result.reserve(command_list.size());
    size_t clip_count = 0u;

    for(const auto &value : command_list)
    {
        const auto &command = read_text(value, "type");
        auto type = magic_enum::enum_cast<command_type_t>(command);

        if(type == command_type_t::fill_rectangle)
        {
            result.push_back(make_unique<fill_rectangle_command>(read_rectangle(get_field(value, "rectangle")), read_color(value)));
        }
        else if(type == command_type_t::outline_rectangle)
        {
            result.push_back(make_unique<outline_rectangle_command>(read_rectangle(get_field(value, "rectangle")), read_color(value), read_thickness(value)));
        }
        else if(type == command_type_t::draw_line)
        {
            result.push_back(make_unique<draw_line_command>(read_coordinate(value, "x1"), read_coordinate(value, "y1"), read_coordinate(value, "x2"), read_coordinate(value, "y2"), read_color(value), read_thickness(value)));
        }
        else if(type == command_type_t::draw_text)
        {
            result.push_back(make_unique<draw_text_command>(read_rectangle(get_field(value, "rectangle")), convert_str_to_u32str(read_text(value, "text")), read_font(get_field(value, "font")), read_color(value), read_boolean(value, "center")));
        }
        else if(type == command_type_t::draw_rich_text)
        {
            auto horizontal = magic_enum::enum_cast<horizontal_alignment_t>(read_text(value, "horizontal_alignment"));
            auto vertical = magic_enum::enum_cast<vertical_alignment_t>(read_text(value, "vertical_alignment"));
            REQUIRE(horizontal.has_value(), error_key_t::drawing_alignment_invalid, "horizontal_alignment");
            REQUIRE(vertical.has_value(), error_key_t::drawing_alignment_invalid, "vertical_alignment");
            result.push_back(make_unique<draw_rich_text_command>(read_rectangle(get_field(value, "rectangle")), read_font(get_field(value, "font")), read_color(value, "foreground_color"), read_boolean(value, "multiline"), *horizontal, *vertical, read_rich_text_list(get_field(value, "rich_text_list"))));
        }
        else if(type == command_type_t::push_clip)
        {
            result.push_back(make_unique<push_clip_command>(read_rectangle(get_field(value, "rectangle"))));
            clip_count++;
        }
        else if(type == command_type_t::pop_clip)
        {
            REQUIRE(clip_count > 0u, error_key_t::drawing_clip_stack_invalid);
            result.push_back(make_unique<pop_clip_command>());
            clip_count--;
        }
        else if(type == command_type_t::fill_ellipse)
        {
            result.push_back(make_unique<fill_ellipse_command>(read_ellipse(get_field(value, "ellipse")), read_color(value)));
        }
        else if(type == command_type_t::outline_ellipse)
        {
            result.push_back(make_unique<outline_ellipse_command>(read_ellipse(get_field(value, "ellipse")), read_color(value), read_thickness(value)));
        }
        else if(type == command_type_t::fill_rounded_rectangle)
        {
            result.push_back(make_unique<fill_rounded_rectangle_command>(read_rectangle(get_field(value, "rectangle")), read_radius(value, "radius_x"), read_radius(value, "radius_y"), read_color(value)));
        }
        else if(type == command_type_t::outline_rounded_rectangle)
        {
            result.push_back(make_unique<outline_rounded_rectangle_command>(read_rectangle(get_field(value, "rectangle")), read_radius(value, "radius_x"), read_radius(value, "radius_y"), read_color(value), read_thickness(value)));
        }
        else if(type == command_type_t::draw_image)
        {
            static constexpr size_t PIXEL_BYTE_COUNT = 4u;
            auto rectangle = read_rectangle(get_field(value, "rectangle"));
            uint64_t width = read_unsigned(get_field(value, "image_width"), "image_width");
            uint64_t height = read_unsigned(get_field(value, "image_height"), "image_height");
            REQUIRE((width > 0u) && (height > 0u), error_key_t::invalid_texture_size);
            REQUIRE(width <= static_cast<uint64_t>(numeric_limits<size_t>::max() / PIXEL_BYTE_COUNT), error_key_t::texture_address_range);
            size_t row_byte_count = static_cast<size_t>(width) * PIXEL_BYTE_COUNT;
            REQUIRE(height <= static_cast<uint64_t>(numeric_limits<size_t>::max() / row_byte_count), error_key_t::texture_address_range);
            size_t expected_byte_count = row_byte_count * static_cast<size_t>(height);
            const auto &pixel_text = read_text(value, "pixel_data");
            REQUIRE(pixel_text.size() == get_base64_encoded_size(expected_byte_count), error_key_t::invalid_texture_pixel_count);
            auto pixel_data = decode_base64(pixel_text);
            REQUIRE(pixel_data.size() == expected_byte_count, error_key_t::invalid_texture_pixel_count);
            double opacity = read_coordinate(value, "opacity");
            REQUIRE((opacity >= 0.0) && (opacity <= 1.0), error_key_t::invalid_drawing_opacity);
            result.push_back(make_unique<draw_image_command>(rectangle, width, height, move(pixel_data), opacity));
        }
        else if(type == command_type_t::draw_screen)
        {
            auto rectangle = read_rectangle(get_field(value, "rectangle"));
            uint64_t screen_id = read_unsigned(get_field(value, "screen_id"), "screen_id");
            bool accept_pointer = value.contains("accept_pointer") && read_boolean(value, "accept_pointer");
            result.push_back(make_unique<draw_screen_command>(rectangle, screen_id, accept_pointer));
        }
        else if(type == command_type_t::fill_path)
        {
            result.push_back(make_unique<fill_path_command>(read_path(get_field(value, "path")), read_color(value)));
        }
        else if(type == command_type_t::outline_path)
        {
            result.push_back(make_unique<outline_path_command>(read_path(get_field(value, "path")), read_color(value), read_thickness(value)));
        }
        else
        {
            fail(error_key_t::drawing_command_invalid, command);
        }
    }

    REQUIRE(clip_count == 0u, error_key_t::drawing_clip_stack_invalid);
    return result;
}