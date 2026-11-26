#include "datetime_selector.h"
#include "common/require.h"
#include "common/text_encoding.h"
#include "core/ui_runtime.h"
#include "render/render_context.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <format>

namespace easyvrui
{
    using namespace std;

    uint8_t datetime_t::get_month_day_count() const
    {
        if(((year < MINIMUM_YEAR) || (year > MAXIMUM_YEAR)) || ((month < 1u) || (month > 12u)))
        {
            return 0u;
        }

        auto last_day = (chrono::year{year} / chrono::month{month}) / chrono::last;
        return static_cast<uint8_t>(static_cast<uint32_t>(last_day.day()));
    }

    bool datetime_t::is_valid() const
    {
        return ((day >= 1u) && (day <= get_month_day_count())) && ((hour < 24u) && ((minute < 60u) && (second < 60u)));
    }

    u32string format_datetime(const datetime_t &value)
    {
        return convert_str_to_u32str(format("{:04}-{:02}-{:02} {:02}:{:02}:{:02}", value.year, value.month, value.day, value.hour, value.minute, value.second));
    }

    datetime_selector::datetime_selector(const u32string &name) : control(name, U"datetime_selector")
    {
        rect.width = FIELD_WIDTH;
        background_color = render_style::INPUT_BACKGROUND_COLOR;
    }

    datetime_selector::~datetime_selector() = default;

    bool datetime_selector::is_focusable() const
    {
        return true;
    }

    optional<datetime_t> datetime_selector::get_datetime() const
    {
        return datetime;
    }

    void datetime_selector::set_datetime(const optional<datetime_t> &value)
    {
        REQUIRE(!value || value->is_valid(), error_key_t::property_type_mismatch, "datetime");
        auto retained_owner = get_retained_owner();
        auto previous = datetime;
        datetime = value;

        if(value && (!previous || ((previous->year != value->year) || (previous->month != value->month))))
        {
            displayed_month = {value->year, value->month};
        }

        notify_property_changed(U"datetime", previous, datetime, &on_datetime_changed);
    }

    datetime_t datetime_selector::get_local_datetime()
    {
        time_t current = chrono::system_clock::to_time_t(chrono::system_clock::now());
        tm local{};
#ifdef _WIN32
        REQUIRE(localtime_s(&local, &current) == 0, error_key_t::operation_failed, "local time");

#else

        REQUIRE(localtime_r(&current, &local) != nullptr, error_key_t::operation_failed, "local time");

#endif

        return {local.tm_year + 1900, static_cast<uint8_t>(local.tm_mon + 1), static_cast<uint8_t>(local.tm_mday), static_cast<uint8_t>(local.tm_hour), static_cast<uint8_t>(local.tm_min), static_cast<uint8_t>(local.tm_sec)};
    }

    rectangle_t datetime_selector::get_popup_rectangle() const
    {
        return get_runtime().get_datetime_popup_rectangle(*this);
    }

    int32_t datetime_selector::get_first_weekday() const
    {
        auto first = (chrono::year{displayed_month.year} / chrono::month{displayed_month.month}) / chrono::day{1u};
        return static_cast<int32_t>(chrono::weekday{chrono::sys_days{first}}.c_encoding());
    }

    optional<int32_t> datetime_selector::get_time_column(double left, double top) const
    {
        if(!popup_open)
        {
            return {};
        }

        auto popup = get_popup_rectangle();
        double x = left - static_cast<double>(popup.left);
        double y = top - static_cast<double>(popup.top);
        double row_height = static_cast<double>(popup.height) / static_cast<double>(POPUP_ROW_COUNT);

        if(((x >= 0.0) && (x < static_cast<double>(popup.width))) && ((y >= (row_height * static_cast<double>(FIRST_TIME_ROW))) && (y < (row_height * static_cast<double>(ACTION_ROW)))))
        {
            return static_cast<int32_t>((x * 3.0) / static_cast<double>(popup.width));
        }

        return {};
    }

    void datetime_selector::set_popup_open(bool value)
    {
        if(popup_open == value)
        {
            return;
        }

        if(value)
        {
            auto current = datetime ? (*datetime) : get_local_datetime();
            displayed_month = {current.year, current.month};
        }

        popup_open = value;
        invalidate();
    }

    void datetime_selector::move_month(int32_t offset)
    {
        int32_t index = (((displayed_month.year - 1) * MONTH_COUNT) + (static_cast<int32_t>(displayed_month.month) - 1)) + offset;
        index = clamp(index, 0, (datetime_t::MAXIMUM_YEAR * MONTH_COUNT) - 1);
        displayed_month = {(index / MONTH_COUNT) + 1, static_cast<uint8_t>((index % MONTH_COUNT) + 1)};
        invalidate();
    }

    void datetime_selector::change_time(int32_t column, int64_t offset)
    {
        static constexpr array<uint8_t datetime_t::*, 3u> TIME_MEMBER_LIST{&datetime_t::hour, &datetime_t::minute, &datetime_t::second};
        auto value = datetime.value_or(displayed_month);
        auto member = TIME_MEMBER_LIST[static_cast<size_t>(column)];
        int64_t limit = (column == 0) ? 24 : 60;
        int64_t next = (static_cast<int64_t>(value.*member) + offset) % limit;
        value.*member = static_cast<uint8_t>((next < 0) ? (next + limit) : next);
        set_datetime(value);
    }

    void datetime_selector::select_at(double left, double top)
    {
        auto popup = get_popup_rectangle();

        if(!popup_open || !ui_runtime::is_point_in_rectangle(popup, left, top))
        {
            set_popup_open(!popup_open);
            return;
        }

        double x = (left - static_cast<double>(popup.left)) / static_cast<double>(popup.width);
        double y = (top - static_cast<double>(popup.top)) / static_cast<double>(popup.height);
        int32_t column = static_cast<int32_t>(x * static_cast<double>(WEEKDAY_COUNT));
        int32_t row = static_cast<int32_t>(y * static_cast<double>(POPUP_ROW_COUNT));

        if(row == 0)
        {
            if(column < 2)
            {
                move_month((column == 0) ? -MONTH_COUNT : -1);
            }
            else if(column >= (WEEKDAY_COUNT - 2))
            {
                move_month((column == (WEEKDAY_COUNT - 1)) ? MONTH_COUNT : 1);
            }
        }
        else if((row >= FIRST_DATE_ROW) && (row < FIRST_TIME_ROW))
        {
            int32_t day = ((((row - FIRST_DATE_ROW) * WEEKDAY_COUNT) + column) - get_first_weekday()) + 1;

            if((day >= 1) && (day <= static_cast<int32_t>(displayed_month.get_month_day_count())))
            {
                auto value = datetime.value_or(displayed_month);
                value.year = displayed_month.year;
                value.month = displayed_month.month;
                value.day = static_cast<uint8_t>(day);
                set_datetime(value);
            }
        }
        else if(row == ACTION_ROW)
        {
            int32_t action = static_cast<int32_t>(x * 3.0);

            if(action == 0)
            {
                auto value = get_local_datetime();
                displayed_month = {value.year, value.month};
                set_datetime(value);
                invalidate();
            }
            else if(action == 1)
            {
                set_datetime(nullopt);
            }
            else
            {
                set_popup_open(false);
            }
        }
        else if(auto time_column = get_time_column(left, top); time_column && (row != (FIRST_TIME_ROW + 1)))
        {
            change_time(*time_column, (row == FIRST_TIME_ROW) ? 1 : -1);
        }
    }

    void datetime_selector::process_input(control_input_event_args_t &event)
    {
        control::process_input(event);

        if(event.type == control_input_type_t::focus_out)
        {
            set_popup_open(false);
        }
        else if(event.type == control_input_type_t::key_down)
        {
            if((event.key == U"Escape") && popup_open)
            {
                set_popup_open(false);
                event.handled = true;
            }
            else if((event.key == U"Enter") || (event.key == U"Space"))
            {
                set_popup_open(!popup_open);
                event.handled = true;
            }
        }
        else if(((event.type == control_input_type_t::scroll) && event.has_position) && !event.horizontal)
        {
            if(auto column = get_time_column(event.left, event.top))
            {
                change_time(*column, -static_cast<int64_t>(event.steps));
                event.handled = true;
            }
        }
    }

    void datetime_selector::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.draw_control(*this);
        context.push_clip(rectangle);
        uint32_t color = get_enabled() ? render_style::TEXT_FOREGROUND_COLOR : render_style::get_disabled_color(render_style::TEXT_FOREGROUND_COLOR);
        double icon_width = min(rectangle.width, render_style::COMBOBOX_BUTTON_WIDTH);
        auto text_rectangle = context.get_inset_rectangle(rectangle, render_style::TEXT_HORIZONTAL_PADDING, icon_width);
        context.push_clip(text_rectangle);
        context.draw_text(datetime ? format_datetime(*datetime) : U"---- -- --  --:--:--", font_t{}, text_rectangle, color);
        context.pop_clip();
        double center_x = (rectangle.left + rectangle.width) - (icon_width * 0.5);
        double center_y = rectangle.top + (rectangle.height * 0.5);
        double radius = min({8.0, icon_width * 0.5, rectangle.height * 0.5});
        context.outline({center_x - radius, center_y - radius, radius * 2.0, radius * 2.0}, color);
        context.draw_line(center_x - radius, center_y - (radius * 0.25), center_x + radius, center_y - (radius * 0.25), color);
        context.draw_line(center_x - (radius * 0.5), center_y - radius, center_x - (radius * 0.5), center_y - (radius * 1.25), color);
        context.draw_line(center_x + (radius * 0.5), center_y - radius, center_x + (radius * 0.5), center_y - (radius * 1.25), color);
        context.pop_clip();
    }

    void datetime_selector::render_overlay(render_context &context) const
    {
        if(!popup_open)
        {
            return;
        }

        auto bounds = get_popup_rectangle();
        render_rectangle_t popup{static_cast<double>(bounds.left), static_cast<double>(bounds.top), static_cast<double>(bounds.width), static_cast<double>(bounds.height)};
        double row_height = popup.height / static_cast<double>(POPUP_ROW_COUNT);
        font_t font;
        font.size = static_cast<uint64_t>(clamp(row_height * 0.7, 1.0, static_cast<double>(font_t::DEFAULT_SIZE)));
        context.fill(popup, render_style::INPUT_BACKGROUND_COLOR);
        context.push_clip(popup);

        auto draw_cell = [&](int32_t row, int32_t column, int32_t count, const u32string &text, bool interactive = false, bool selected = false, int32_t span = 1)
        {
            double cell_width = popup.width / static_cast<double>(count);
            render_rectangle_t cell{popup.left + (cell_width * static_cast<double>(column)), popup.top + (row_height * static_cast<double>(row)), cell_width * static_cast<double>(span), row_height};

            if(selected)
            {
                context.fill(cell, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
            }
            else if(interactive && context.is_hovered(*this, cell))
            {
                context.fill(cell, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
            }

            context.draw_text(text, font, cell, render_style::TEXT_FOREGROUND_COLOR, true);
        };

        draw_cell(0, 0, WEEKDAY_COUNT, U"<<", true);
        draw_cell(0, 1, WEEKDAY_COUNT, U"<", true);
        draw_cell(0, 2, WEEKDAY_COUNT, convert_str_to_u32str(format("{:04}-{:02}", displayed_month.year, displayed_month.month)), false, false, 3);
        draw_cell(0, 5, WEEKDAY_COUNT, U">", true);
        draw_cell(0, 6, WEEKDAY_COUNT, U">>", true);
        static constexpr array<const char32_t *, WEEKDAY_COUNT> WEEKDAY_LIST{U"Su", U"Mo", U"Tu", U"We", U"Th", U"Fr", U"Sa"};

        for(int32_t column = 0;column < WEEKDAY_COUNT;column++)
        {
            draw_cell(1, column, WEEKDAY_COUNT, WEEKDAY_LIST[static_cast<size_t>(column)]);
        }

        int32_t first = get_first_weekday();
        int32_t day_count = static_cast<int32_t>(displayed_month.get_month_day_count());
        bool selected_month = datetime && ((datetime->year == displayed_month.year) && (datetime->month == displayed_month.month));

        for(int32_t day = 1;day <= day_count;day++)
        {
            int32_t index = (first + day) - 1;
            draw_cell(FIRST_DATE_ROW + (index / WEEKDAY_COUNT), index % WEEKDAY_COUNT, WEEKDAY_COUNT, convert_str_to_u32str(to_string(day)), true, selected_month && (static_cast<int32_t>(datetime->day) == day));
        }

        static constexpr array<const char32_t *, 3u> TIME_LABEL_LIST{U"HH", U"MM", U"SS"};
        auto value = datetime.value_or(displayed_month);
        array<uint8_t, 3u> time_list{value.hour, value.minute, value.second};

        for(int32_t column = 0;column < 3;column++)
        {
            size_t index = static_cast<size_t>(column);
            draw_cell(FIRST_TIME_ROW, column, 3, U"+", true);
            draw_cell(FIRST_TIME_ROW + 1, column, 3, (u32string(TIME_LABEL_LIST[index]) + U"  ") + convert_str_to_u32str(format("{:02}", time_list[index])));
            draw_cell(FIRST_TIME_ROW + 2, column, 3, U"−", true);
        }

        draw_cell(ACTION_ROW, 0, 3, U"Now", true);
        draw_cell(ACTION_ROW, 1, 3, U"Clear", true);
        draw_cell(ACTION_ROW, 2, 3, U"OK", true);
        context.pop_clip();
        context.outline(popup, render_style::ITEM_LIST_OUTLINE_COLOR);
    }
}