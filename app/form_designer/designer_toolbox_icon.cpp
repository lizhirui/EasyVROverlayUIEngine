#include "designer_toolbox_icon.h"
#include <easyvrui.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include <numbers>

using namespace std;
using namespace easyvrui;

designer_toolbox_icon::designer_toolbox_icon() : pixel_buffer(static_cast<size_t>((IMAGE_SIZE * IMAGE_SIZE) * PIXEL_CHANNEL_COUNT), uint8_t{0u})
{
}

void designer_toolbox_icon::draw_pixel(int64_t left, int64_t top, uint32_t color)
{
    if(((left < 0) || (top < 0)) || ((left >= IMAGE_SIZE) || (top >= IMAGE_SIZE)))
    {
        return;
    }

    size_t offset = static_cast<size_t>(((top * IMAGE_SIZE) + left) * PIXEL_CHANNEL_COUNT);
    pixel_buffer[offset] = static_cast<uint8_t>(color >> 24u);
    pixel_buffer[offset + size_t{1u}] = static_cast<uint8_t>(color >> 16u);
    pixel_buffer[offset + size_t{2u}] = static_cast<uint8_t>(color >> 8u);
    pixel_buffer[offset + size_t{3u}] = static_cast<uint8_t>(color);
}

void designer_toolbox_icon::draw_line(int64_t left, int64_t top, int64_t right, int64_t bottom, uint32_t color)
{
    int64_t count = max(abs(right - left), abs(bottom - top));

    for(int64_t index = 0;index <= count;index++)
    {
        double fraction = (count == 0) ? 0.0 : (static_cast<double>(index) / static_cast<double>(count));
        draw_pixel(left + static_cast<int64_t>(round(static_cast<double>(right - left) * fraction)), top + static_cast<int64_t>(round(static_cast<double>(bottom - top) * fraction)), color);
    }
}

void designer_toolbox_icon::draw_box(int64_t left, int64_t top, int64_t right, int64_t bottom, uint32_t color)
{
    draw_line(left, top, right, top, color);
    draw_line(right, top, right, bottom, color);
    draw_line(right, bottom, left, bottom, color);
    draw_line(left, bottom, left, top, color);
}

void designer_toolbox_icon::draw_raster_list(span<const raster_segment_t> segment_list)
{
    for(const auto &segment : segment_list)
    {
        if(segment.rectangle)
        {
            draw_box(segment.left, segment.top, segment.right, segment.bottom, segment.color);
        }
        else
        {
            draw_line(segment.left, segment.top, segment.right, segment.bottom, segment.color);
        }
    }
}

void designer_toolbox_icon::render_primitive_list(render_context &context, const render_rectangle_t &rectangle, span<const primitive_t> primitive_list)
{
    for(const auto &primitive : primitive_list)
    {
        auto geometry = primitive.geometry;
        double left = rectangle.left + geometry.left;
        double top = rectangle.top + geometry.top;

        switch(primitive.operation)
        {
            case primitive_operation_t::line:
            {
                context.draw_line(left, top, rectangle.left + geometry.width, rectangle.top + geometry.height, primitive.color, OUTLINE_THICKNESS);
                break;
            }

            case primitive_operation_t::fill_rectangle:
            {
                context.fill(render_rectangle_t{left, top, geometry.width, geometry.height}, primitive.color);
                break;
            }

            case primitive_operation_t::outline_rectangle:
            {
                context.outline(render_rectangle_t{left, top, geometry.width, geometry.height}, primitive.color, OUTLINE_THICKNESS);
                break;
            }

            case primitive_operation_t::fill_ellipse:
            {
                context.fill_ellipse(left, top, geometry.width, geometry.height, primitive.color);
                break;
            }

            case primitive_operation_t::outline_ellipse:
            {
                context.outline_ellipse(left, top, geometry.width, geometry.height, primitive.color, OUTLINE_THICKNESS);
                break;
            }
        }
    }
}

void designer_toolbox_icon::draw_command(const u32string &command)
{
    if(command == U"new_file")
    {
        draw_raster_list(NEW_FILE_SEGMENT_LIST);
    }
    else if(command == U"open_file")
    {
        draw_raster_list(OPEN_FILE_SEGMENT_LIST);
    }
    else if(command == U"save_file")
    {
        draw_raster_list(SAVE_FILE_SEGMENT_LIST);
    }
    else if((command == U"undo") || (command == U"redo"))
    {
        bool reverse = command == U"redo";
        int64_t head = reverse ? ARROW_RIGHT : ARROW_LEFT;
        int64_t tail = reverse ? ARROW_LEFT : ARROW_RIGHT;
        int64_t direction = reverse ? int64_t{-1} : int64_t{1};
        draw_line(head, ARROW_SHAFT_TOP, tail, ARROW_SHAFT_TOP, ACCENT);
        draw_line(tail, ARROW_SHAFT_TOP, tail, ARROW_BOTTOM, ACCENT);
        draw_line(head, ARROW_SHAFT_TOP, head + (ARROW_HEAD_LENGTH * direction), ARROW_TOP, INK);
        draw_line(head, ARROW_SHAFT_TOP, head + (ARROW_HEAD_LENGTH * direction), ARROW_HEAD_BOTTOM, INK);
    }
    else if(command == U"copy")
    {
        draw_raster_list(COPY_SEGMENT_LIST);
    }
    else if(command == U"cut")
    {
        draw_raster_list(CUT_SEGMENT_LIST);
    }
    else if(command == U"paste")
    {
        draw_raster_list(PASTE_SEGMENT_LIST);
    }
    else if(((command == U"zoom_in") || (command == U"zoom_out")) || (command == U"zoom_reset"))
    {
        for(int64_t degree = 0;degree < ZOOM_CIRCLE_DEGREE_COUNT;degree++)
        {
            double angle = (static_cast<double>(degree) * numbers::pi_v<double>) / HALF_TURN_DEGREE_COUNT;
            draw_pixel(ZOOM_CIRCLE_CENTER + static_cast<int64_t>(round(cos(angle) * static_cast<double>(ZOOM_CIRCLE_RADIUS))), ZOOM_CIRCLE_CENTER + static_cast<int64_t>(round(sin(angle) * static_cast<double>(ZOOM_CIRCLE_RADIUS))), INK);
        }

        draw_line(ZOOM_HANDLE_LINE[0u], ZOOM_HANDLE_LINE[1u], ZOOM_HANDLE_LINE[2u], ZOOM_HANDLE_LINE[3u], ACCENT);

        if(command == U"zoom_reset")
        {
            draw_line(ZOOM_PLUS_LINE[0u], ZOOM_PLUS_LINE[1u], ZOOM_PLUS_LINE[2u], ZOOM_PLUS_LINE[3u], ACCENT);
            draw_line(ZOOM_RESET_HEAD_LINE[0u], ZOOM_RESET_HEAD_LINE[1u], ZOOM_RESET_HEAD_LINE[2u], ZOOM_RESET_HEAD_LINE[3u], ACCENT);
        }
        else
        {
            draw_line(ZOOM_MINUS_LINE[0u], ZOOM_MINUS_LINE[1u], ZOOM_MINUS_LINE[2u], ZOOM_MINUS_LINE[3u], ACCENT);

            if(command == U"zoom_in")
            {
                draw_line(ZOOM_PLUS_LINE[0u], ZOOM_PLUS_LINE[1u], ZOOM_PLUS_LINE[2u], ZOOM_PLUS_LINE[3u], ACCENT);
            }
        }
    }
    else if(command == U"run_preview")
    {
        for(int64_t column = 0;column < PREVIEW_COLUMN_COUNT;column++)
        {
            int64_t inset = (PREVIEW_HALF_HEIGHT * column) / (PREVIEW_COLUMN_COUNT - int64_t{1});
            draw_line(PREVIEW_LEFT + column, PREVIEW_TOP + inset, PREVIEW_LEFT + column, PREVIEW_BOTTOM - inset, ACCENT);
        }
    }
    else if(command == U"stop_preview")
    {
        for(int64_t row = STOP_RECTANGLE[1u];row <= STOP_RECTANGLE[3u];row++)
        {
            draw_line(STOP_RECTANGLE[0u], row, STOP_RECTANGLE[2u], row, ACCENT);
        }
    }
}

shared_ptr<const drawing_image> designer_toolbox_icon::create_command_image(const u32string &command)
{
    designer_toolbox_icon renderer;
    renderer.draw_command(command);
    return make_shared<drawing_image>(static_cast<uint64_t>(IMAGE_SIZE), static_cast<uint64_t>(IMAGE_SIZE), move(renderer.pixel_buffer));
}

void designer_toolbox_icon::render_control(render_context &context, symbol_t type, const render_rectangle_t &rectangle)
{
    if(type == symbol_t::label)
    {
        render_primitive_list(context, rectangle, LABEL_PRIMITIVE_LIST);
    }
    else if(type == symbol_t::checkbox)
    {
        render_primitive_list(context, rectangle, CHECKBOX_PRIMITIVE_LIST);
    }
    else if(type == symbol_t::radiobutton)
    {
        render_primitive_list(context, rectangle, RADIOBUTTON_PRIMITIVE_LIST);
    }
    else if(type == symbol_t::slider)
    {
        render_primitive_list(context, rectangle, SLIDER_PRIMITIVE_LIST);
    }
    else
    {
        render_rectangle_t frame{rectangle.left + CONTROL_FRAME.left, rectangle.top + CONTROL_FRAME.top, CONTROL_FRAME.width, CONTROL_FRAME.height};
        context.fill(frame, BACKGROUND_COLOR);
        context.outline(frame, INK, OUTLINE_THICKNESS);

        if(type == symbol_t::button)
        {
            render_primitive_list(context, rectangle, BUTTON_PRIMITIVE_LIST);
        }
        else if(type == symbol_t::datetime_selector)
        {
            render_primitive_list(context, rectangle, CALENDAR_PRIMITIVE_LIST);
        }
        else if(((type == symbol_t::textbox) || (type == symbol_t::combobox)) || (type == symbol_t::numericupdown))
        {
            render_primitive_list(context, rectangle, TEXTBOX_PRIMITIVE_LIST);

            if(type != symbol_t::textbox)
            {
                render_primitive_list(context, rectangle, COMBOBOX_ARROW_PRIMITIVE_LIST);

                if(type == symbol_t::numericupdown)
                {
                    render_primitive_list(context, rectangle, NUMERICUPDOWN_ARROW_PRIMITIVE_LIST);
                }
            }
        }
        else if(type == symbol_t::progressbar)
        {
            render_primitive_list(context, rectangle, PROGRESSBAR_PRIMITIVE_LIST);
        }
        else if(((type == symbol_t::grid) || (type == symbol_t::listview)) || (type == symbol_t::listbox))
        {
            render_primitive_list(context, rectangle, LIST_PRIMITIVE_LIST);

            if(type != symbol_t::listbox)
            {
                render_primitive_list(context, rectangle, LIST_COLUMN_PRIMITIVE_LIST);
            }
        }
        else if(type == symbol_t::treeview)
        {
            render_primitive_list(context, rectangle, TREEVIEW_PRIMITIVE_LIST);
        }
        else if(type == symbol_t::tabcontrol)
        {
            render_primitive_list(context, rectangle, TABCONTROL_PRIMITIVE_LIST);
        }
        else if(type == symbol_t::scrollpanel)
        {
            render_primitive_list(context, rectangle, SCROLLPANEL_PRIMITIVE_LIST);
        }
        else if((type == symbol_t::image) || (type == symbol_t::screen))
        {
            render_primitive_list(context, rectangle, IMAGE_PRIMITIVE_LIST);

            if(type == symbol_t::screen)
            {
                render_primitive_list(context, rectangle, SCREEN_STAND_PRIMITIVE_LIST);
            }
        }
        else if(type == symbol_t::splitter)
        {
            render_primitive_list(context, rectangle, SPLITTER_PRIMITIVE_LIST);
        }
        else if(type == symbol_t::panel)
        {
            render_primitive_list(context, rectangle, PANEL_PRIMITIVE_LIST);
        }
    }
}