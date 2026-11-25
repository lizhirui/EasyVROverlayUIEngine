#include "drawing_buffer.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/common/require.h"
#include "drawing_path.h"
#include "easyvrui/common/drawing_validation.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/render/render_context.h"
#include <array>
#include <utility>
#include <cstdint>
#include <string>
#include <string_view>
#include <memory>

using namespace std;
using nlohmann::json;

class drawing_buffer::implementation
{
    public:
        json command_list = json::array();
        size_t clip_count = 0u;
};

json drawing_buffer::encode_rectangle(double left, double top, double width, double height)
{
    easyvrui::validate_drawing_rectangle(left, top, width, height);
    return {{"left", left}, {"top", top}, {"width", width}, {"height", height}};
}

json drawing_buffer::encode_ellipse(double center_x, double center_y, double radius_x, double radius_y)
{
    easyvrui::validate_drawing_radius_pair(radius_x, radius_y);
    easyvrui::validate_drawing_coordinate_list(array<double, 6u>{center_x, center_y, center_x - radius_x, center_x + radius_x, center_y - radius_y, center_y + radius_y});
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
                easyvrui::fail(easyvrui::error_key_t::invalid_drawing_path);
            }
        }
    }

    return {{"fill_rule", (path.get_fill_rule() == drawing_fill_rule_t::even_odd) ? "even_odd" : "non_zero"}, {"segment_list", move(segment_list)}};
}

drawing_buffer::drawing_buffer() : state(make_unique<implementation>())
{
}

drawing_buffer::~drawing_buffer() = default;
drawing_buffer::drawing_buffer(drawing_buffer &&other) noexcept = default;
drawing_buffer &drawing_buffer::operator=(drawing_buffer &&other) noexcept = default;

void drawing_buffer::clear()
{
    state->command_list.clear();
    state->clip_count = 0u;
}

const json &drawing_buffer::get_command_list() const
{
    easyvrui::REQUIRE(state->clip_count == 0u, easyvrui::error_key_t::invalid_drawing_path);
    return state->command_list;
}

void drawing_buffer::fill(double left, double top, double width, double height, uint32_t color)
{
    state->command_list.push_back({{"type", "fill_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"color", color}});
}

void drawing_buffer::outline(double left, double top, double width, double height, uint32_t color, double thickness)
{
    easyvrui::validate_drawing_thickness(thickness);
    state->command_list.push_back({{"type", "outline_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness)
{
    easyvrui::validate_drawing_coordinate_list(array<double, 4u>{x1, y1, x2, y2});
    easyvrui::validate_drawing_thickness(thickness);
    state->command_list.push_back({{"type", "draw_line"}, {"x1", x1}, {"y1", y1}, {"x2", x2}, {"y2", y2}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::draw_text(string_view text, string_view family, uint64_t size, bool bold, bool italic, double left, double top, double width, double height, uint32_t color, bool center, bool underline, bool strikethrough)
{
    easyvrui::REQUIRE(!family.empty() && (family.find('\0') == string_view::npos), easyvrui::error_key_t::font_family_invalid);
    easyvrui::REQUIRE(size > 0u, easyvrui::error_key_t::font_size_invalid);
    easyvrui::convert_str_to_u32str(string(family));
    easyvrui::convert_str_to_u32str(string(text));
    state->command_list.push_back({{"type", "draw_text"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"text", text}, {"font", {{"family", family}, {"size", size}, {"bold", bold}, {"italic", italic}, {"underline", underline}, {"strikethrough", strikethrough}}}, {"color", color}, {"center", center}});
}

void drawing_buffer::draw_rich_text(const vector<easyvrui::rich_text_t> &value, const easyvrui::font_t &font, const easyvrui::render_rectangle_t &rectangle, uint32_t color, bool multiline, easyvrui::horizontal_alignment_t horizontal, easyvrui::vertical_alignment_t vertical)
{
    if(value.empty())
    {
        return;
    }

    json run_list = json::array();

    for(const auto &run : value)
    {
        json face = json::object();

        auto set_optional = [](json &target, const char *key, const auto &field)
        {
            if(field)
            {
                target[key] = *field;
            }
        };

        if(run.font.family)
        {
            face["family"] = easyvrui::convert_u32str_to_str(*run.font.family);
        }

        set_optional(face, "size", run.font.size);
        set_optional(face, "bold", run.font.bold);
        set_optional(face, "italic", run.font.italic);
        set_optional(face, "underline", run.font.underline);
        set_optional(face, "strikethrough", run.font.strikethrough);
        json entry{{"text", easyvrui::convert_u32str_to_str(run.text)}, {"font", move(face)}};
        set_optional(entry, "foreground_color", run.foreground_color);
        set_optional(entry, "background_color", run.background_color);
        run_list.push_back(move(entry));
    }

    static constexpr array<const char *, 3u> HORIZONTAL_LIST{"left", "center", "right"};
    static constexpr array<const char *, 3u> VERTICAL_LIST{"top", "center", "bottom"};
    size_t horizontal_index = static_cast<size_t>(horizontal);
    size_t vertical_index = static_cast<size_t>(vertical);
    easyvrui::REQUIRE((horizontal_index < HORIZONTAL_LIST.size()) && (vertical_index < VERTICAL_LIST.size()), easyvrui::error_key_t::property_type_mismatch, "rich text alignment");
    state->command_list.push_back({{"type", "draw_rich_text"}, {"rectangle", encode_rectangle(rectangle.left, rectangle.top, rectangle.width, rectangle.height)}, {"font", {{"family", easyvrui::convert_u32str_to_str(font.family)}, {"size", font.size}, {"bold", font.bold}, {"italic", font.italic}, {"underline", font.underline}, {"strikethrough", font.strikethrough}}}, {"foreground_color", color}, {"multiline", multiline}, {"horizontal_alignment", HORIZONTAL_LIST[horizontal_index]}, {"vertical_alignment", VERTICAL_LIST[vertical_index]}, {"rich_text_list", move(run_list)}});
}

void drawing_buffer::push_clip(double left, double top, double width, double height)
{
    state->command_list.push_back({{"type", "push_clip"}, {"rectangle", encode_rectangle(left, top, width, height)}});
    state->clip_count++;
}

void drawing_buffer::pop_clip()
{
    easyvrui::REQUIRE(state->clip_count > 0u, easyvrui::error_key_t::invalid_drawing_path);
    state->command_list.push_back({{"type", "pop_clip"}});
    state->clip_count--;
}

void drawing_buffer::fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color)
{
    state->command_list.push_back({{"type", "fill_ellipse"}, {"ellipse", encode_ellipse(center_x, center_y, radius_x, radius_y)}, {"color", color}});
}

void drawing_buffer::outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness)
{
    easyvrui::validate_drawing_thickness(thickness);
    state->command_list.push_back({{"type", "outline_ellipse"}, {"ellipse", encode_ellipse(center_x, center_y, radius_x, radius_y)}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::fill_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color)
{
    easyvrui::validate_drawing_radius_pair(radius_x, radius_y);
    state->command_list.push_back({{"type", "fill_rounded_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"radius_x", radius_x}, {"radius_y", radius_y}, {"color", color}});
}

void drawing_buffer::outline_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color, double thickness)
{
    easyvrui::validate_drawing_radius_pair(radius_x, radius_y);
    easyvrui::validate_drawing_thickness(thickness);
    state->command_list.push_back({{"type", "outline_rounded_rectangle"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"radius_x", radius_x}, {"radius_y", radius_y}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::draw_image(double left, double top, double width, double height, uint64_t image_width, uint64_t image_height, span<const uint8_t> pixel_data, double opacity)
{
    easyvrui::validate_drawing_opacity(opacity);
    easyvrui::validate_drawing_image(image_width, image_height, pixel_data.size());
    state->command_list.push_back({{"type", "draw_image"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"image_width", image_width}, {"image_height", image_height}, {"pixel_data", easyvrui::encode_base64(pixel_data)}, {"opacity", opacity}});
}

void drawing_buffer::draw_screen(double left, double top, double width, double height, uint64_t screen_id, bool accept_pointer)
{
    state->command_list.push_back({{"type", "draw_screen"}, {"rectangle", encode_rectangle(left, top, width, height)}, {"screen_id", screen_id}});

    if(accept_pointer)
    {
        state->command_list.back()["accept_pointer"] = true;
    }
}

void drawing_buffer::fill_path(const drawing_path &path, uint32_t color)
{
    state->command_list.push_back({{"type", "fill_path"}, {"path", encode_path(path)}, {"color", color}});
}

void drawing_buffer::outline_path(const drawing_path &path, uint32_t color, double thickness)
{
    easyvrui::validate_drawing_thickness(thickness);
    state->command_list.push_back({{"type", "outline_path"}, {"path", encode_path(path)}, {"color", color}, {"thickness", thickness}});
}

void drawing_buffer::fill_circle(double center_x, double center_y, double radius, uint32_t color)
{
    fill_ellipse(center_x, center_y, radius, radius, color);
}

void drawing_buffer::draw_circle(double center_x, double center_y, double radius, uint32_t color, double thickness)
{
    outline_ellipse(center_x, center_y, radius, radius, color, thickness);
}