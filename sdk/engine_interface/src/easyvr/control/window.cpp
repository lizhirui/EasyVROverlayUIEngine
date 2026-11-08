#include "window.h"
#include "core/ui_runtime.h"
#include "common/value.h"
#include "geometry/quat.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_set>
#include <memory>
#include <optional>
#include <set>

namespace easyvr
{
    using namespace std;

    void window::set_orientation(const quat_t &value)
    {
        auto normalized = value.get_normalized();
        auto angle = normalized.get_euler_angle_vector();
        auto change = get_change_guard();
        orientation = normalized;
        rotation = angle;
    }

    window::window(const u32string &name) : container_control(name, U"window"), title(name)
    {
        get_runtime().register_window(*this);
        title_font.size = render_style::WINDOW_TITLE_FONT_SIZE;
        set_background_color(render_style::WINDOW_BACKGROUND_COLOR);
        set_visible(false);
        set_rect(rectangle_t{0u, 0u, render_style::DEFAULT_WINDOW_WIDTH, render_style::DEFAULT_WINDOW_HEIGHT});
    }

    const u32string &window::get_title() const
    {
        return title;
    }

    void window::set_visible(bool value)
    {
        if(value)
        {
            get_runtime().show(*this);
        }
        else
        {
            get_runtime().hide(*this);
        }
    }

    void window::set_title(const u32string &value)
    {
        auto change = get_change_guard();
        title = value;
    }

    uint32_t window::get_title_foreground_color() const
    {
        return title_foreground_color;
    }

    void window::set_title_foreground_color(uint32_t value)
    {
        auto change = get_change_guard();
        title_foreground_color = value;
    }

    uint32_t window::get_title_background_color() const
    {
        return title_background_color;
    }

    void window::set_title_background_color(uint32_t value)
    {
        auto change = get_change_guard();
        title_background_color = value;
    }

    const font_t &window::get_title_font() const
    {
        return title_font;
    }

    void window::set_title_font(const font_t &value)
    {
        auto change = get_change_guard();
        REQUIRE(!value.family.empty() && (value.family.find(U'\0') == u32string::npos), error_key_t::title_font_family_invalid);
        REQUIRE(value.size > 0u, error_key_t::title_font_size_invalid);
        title_font = value;
    }

    double window::get_physical_scale() const
    {
        return physical_scale;
    }

    void window::set_physical_scale(double value)
    {
        auto change = get_change_guard();
        REQUIRE(isfinite(value) && (value > 0.0), error_key_t::physical_scale_invalid);
        physical_scale = value;
    }

    const vec3_t &window::get_position() const
    {
        return position;
    }

    void window::set_position(const vec3_t &value)
    {
        auto change = get_change_guard();
        REQUIRE((isfinite(value.x) && isfinite(value.y)) && isfinite(value.z), error_key_t::position_invalid);
        position = value;
    }

    const vec3_t &window::get_rotation() const
    {
        return rotation;
    }

    void window::set_rotation(const vec3_t &value)
    {
        auto change = get_change_guard();
        REQUIRE((isfinite(value.x) && isfinite(value.y)) && isfinite(value.z), error_key_t::rotation_invalid);
        orientation = quat_t::create_from_euler(value);
        rotation = value;
    }

    const reference_object_t &window::get_reference_object() const
    {
        return reference_object;
    }

    void window::set_reference_object(const reference_object_t &value)
    {
        auto change = get_change_guard();
        REQUIRE(!get_reference_object_type_name(value.type).empty(), error_key_t::invalid_reference_object_type);

        if(value.is_window())
        {
            auto &runtime = get_runtime();
            auto reference_window = runtime.get_window_by_id(value.window);
            REQUIRE(reference_window && !reference_window->get_closed(), error_key_t::invalid_reference_owner);
            unordered_set<uint64_t> visited{get_id()};

            while(reference_window)
            {
                REQUIRE(visited.insert(reference_window->get_id()).second, error_key_t::cyclic_reference_object);
                const auto &next = reference_window->get_reference_object();
                reference_window = next.is_window() ? runtime.get_window_by_id(next.window) : nullptr;
            }
        }

        reference_object = value;
        get_runtime().clear_reference_pose(*this);
    }

    bool window::get_show_title_bar() const
    {
        return show_title_bar;
    }

    void window::set_show_title_bar(bool value)
    {
        auto change = get_change_guard();
        show_title_bar = value;

        if(!value)
        {
            get_runtime().cancel_title_interaction(*this);
        }
    }

    const set<reference_object_type_t> &window::get_tracking_mode_set() const
    {
        return tracking_mode_set;
    }

    void window::set_tracking_mode_set(const set<reference_object_type_t> &value)
    {
        auto change = get_change_guard();

        for(auto mode : value)
        {
            REQUIRE(find(TRACKING_ORDER.begin(), TRACKING_ORDER.end(), mode) != TRACKING_ORDER.end(), error_key_t::invalid_reference_object_type);
        }

        if(tracking_mode_set != value)
        {
            get_runtime().cancel_title_interaction(*this);
            tracking_mode_set = value;
        }
    }

    double window::get_rotation_frame_thickness() const
    {
        if((!get_movable() || get_auxiliary()) || ((static_cast<double>(get_rect().width) < ROTATION_HANDLE_MINIMUM_SIZE) || (static_cast<double>(get_rect().height) < ROTATION_HANDLE_MINIMUM_SIZE)))
        {
            return 0.0;
        }

        return FRAME_THICKNESS;
    }

    render_rectangle_t window::get_body_rectangle() const
    {
        double thickness = get_rotation_frame_thickness();
        return {thickness, thickness, static_cast<double>(get_rect().width) - (thickness * 2.0), static_cast<double>(get_rect().height) - (thickness * 2.0)};
    }

    double window::get_content_top() const
    {
        auto body = get_body_rectangle();
        return body.top + (get_show_title_bar() ? min(render_style::WINDOW_TITLE_HEIGHT, body.height) : 0.0);
    }

    render_rectangle_t window::get_close_button_rectangle() const
    {
        auto body = get_body_rectangle();
        double width = get_show_close_button() ? min(body.width, render_style::WINDOW_CLOSE_BUTTON_WIDTH) : 0.0;
        return {(body.left + body.width) - width, body.top, width, get_content_top() - body.top};
    }

    render_rectangle_t window::get_rotation_handle_rectangle(size_t index) const
    {
        double thickness = get_rotation_frame_thickness();

        if((thickness <= 0.0) || (index >= ROTATION_HANDLE_COUNT))
        {
            return {};
        }

        double width = static_cast<double>(get_rect().width);
        double height = static_cast<double>(get_rect().height);
        const auto &direction = ROTATION_HANDLE_DIRECTION_LIST[index];
        double handle_width = (direction.x == 0.0) ? min(HANDLE_LENGTH, width - ((thickness + BAR_GAP) * 2.0)) : thickness;
        double handle_height = (direction.y == 0.0) ? min(HANDLE_LENGTH, height - ((thickness + BAR_GAP) * 2.0)) : thickness;
        double left = (direction.x == 0.0) ? ((width - handle_width) * 0.5) : ((direction.x > 0.0) ? (width - handle_width) : 0.0);
        double top = (direction.y == 0.0) ? ((height - handle_height) * 0.5) : ((direction.y > 0.0) ? 0.0 : (height - handle_height));
        return {left, top, handle_width, handle_height};
    }

    optional<size_t> window::get_rotation_handle_at(double left, double top) const
    {
        if(!isfinite(left) || !isfinite(top))
        {
            return nullopt;
        }

        for(size_t index = 0u;index < ROTATION_HANDLE_COUNT;index++)
        {
            auto rectangle = get_rotation_handle_rectangle(index);

            if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
            {
                return nullopt;
            }

            if(((left >= rectangle.left) && (left < (rectangle.left + rectangle.width))) && ((top >= rectangle.top) && (top < (rectangle.top + rectangle.height))))
            {
                return index;
            }
        }

        return nullopt;
    }

    vec3_t window::get_rotation_axis(size_t first, size_t second) const
    {
        if(((first >= ROTATION_HANDLE_COUNT) || (second >= ROTATION_HANDLE_COUNT)) || (first == second))
        {
            return {};
        }

        if(((first + ROTATION_HANDLE_OPPOSITE_OFFSET) % ROTATION_HANDLE_COUNT) == second)
        {
            return vec3_t{0.0, 0.0, 1.0}.calculate_cross_product((ROTATION_HANDLE_DIRECTION_LIST[second] - ROTATION_HANDLE_DIRECTION_LIST[first]).get_normalized());
        }

        return {0.0, 0.0, 1.0};
    }

    void window::render_rotation_handle(render_context &context) const
    {
        if(get_rotation_handle_rectangle(0u).width <= 0.0)
        {
            return;
        }

        array<bool, ROTATION_HANDLE_COUNT> hovered{};
        array<bool, ROTATION_HANDLE_COUNT> selected{};
        optional<size_t> preview_first;
        optional<size_t> preview_second;

        for(const auto &[hand, pointer] : get_runtime().pointer_map)
        {
            if((pointer.hover && (pointer.hover->window == get_id())) && (pointer.hover->rotation_handle && ((*pointer.hover->rotation_handle) < ROTATION_HANDLE_COUNT)))
            {
                hovered[*pointer.hover->rotation_handle] = true;
            }

            if((!pointer.capture || (pointer.capture->window != get_id())) || ((pointer.capture->target != interaction_target_t::rotate) || (!pointer.capture->rotation_handle || ((*pointer.capture->rotation_handle) >= ROTATION_HANDLE_COUNT))))
            {
                continue;
            }

            size_t first = *pointer.capture->rotation_handle;
            selected[first] = true;

            for(const auto &[other_hand, other] : get_runtime().pointer_map)
            {
                if(hand == other_hand)
                {
                    continue;
                }

                optional<size_t> second;

                if((other.capture && (other.capture->window == get_id())) && (other.capture->target == interaction_target_t::rotate))
                {
                    second = other.capture->rotation_handle;
                }
                else if(other.hover && (other.hover->window == get_id()))
                {
                    second = other.hover->rotation_handle;
                }

                if((second && ((*second) < ROTATION_HANDLE_COUNT)) && ((*second) != first))
                {
                    preview_first = first;
                    preview_second = second;
                }
            }
        }

        for(size_t index = 0u;index < ROTATION_HANDLE_COUNT;index++)
        {
            auto rectangle = get_rotation_handle_rectangle(index);
            uint32_t color = selected[index] ? render_style::FOCUSED_OUTLINE_COLOR : (hovered[index] ? render_style::HOVERED_OUTLINE_COLOR : get_title_foreground_color());
            context.fill(rectangle, color);
            context.outline(context.get_inset_rectangle(rectangle, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET), render_style::WINDOW_BACKGROUND_COLOR);
        }

        auto body = get_body_rectangle();
        double label_top = ((body.top + body.height) - ROTATION_AXIS_LABEL_HEIGHT) - ROTATION_AXIS_LABEL_INSET;

        if((preview_first && preview_second) && ((body.width >= (ROTATION_AXIS_LABEL_WIDTH + (ROTATION_AXIS_LABEL_INSET * 2.0))) && (label_top >= get_content_top())))
        {
            auto axis = get_rotation_axis(*preview_first, *preview_second);
            u32string label;

            if(axis.z != 0.0)
            {
                label = U"Z";
            }
            else if(axis.x == 0.0)
            {
                label = U"Y";
            }
            else if(axis.y == 0.0)
            {
                label = U"X";
            }
            else
            {
                label = ((axis.x * axis.y) > 0.0) ? U"X+Y" : U"X-Y";
            }

            render_rectangle_t label_rectangle{body.left + ((body.width - ROTATION_AXIS_LABEL_WIDTH) * 0.5), label_top, ROTATION_AXIS_LABEL_WIDTH, ROTATION_AXIS_LABEL_HEIGHT};
            auto font = get_title_font();
            font.size = ROTATION_AXIS_LABEL_FONT_SIZE;
            context.push_clip(body);
            context.fill(label_rectangle, get_background_color());
            context.draw_text(label, font, label_rectangle, render_style::FOCUSED_OUTLINE_COLOR, true);
            context.pop_clip();
        }
    }

    render_rectangle_t window::get_tracking_button_rectangle() const
    {
        auto body = get_body_rectangle();
        auto close_button = get_close_button_rectangle();
        double right = close_button.left;
        double width = get_tracking_mode_set().empty() ? 0.0 : min(max(0.0, right - body.left), render_style::WINDOW_TRACKING_BUTTON_WIDTH);
        return {right - width, body.top, width, get_content_top() - body.top};
    }

    render_rectangle_t window::get_tracking_popup_rectangle() const
    {
        auto body = get_body_rectangle();
        auto button = get_tracking_button_rectangle();
        double width = min(render_style::WINDOW_TRACKING_POPUP_WIDTH, body.width);
        double top = get_content_top();
        double height = min(static_cast<double>(get_tracking_mode_set().size()) * render_style::WINDOW_TRACKING_ROW_HEIGHT, max(0.0, (body.top + body.height) - top));
        double left = max(body.left, (button.left + button.width) - width);
        return {left, top, width, height};
    }

    optional<reference_object_type_t> window::get_tracking_mode_at(double left, double top) const
    {
        if(((!tracking_popup_open || !get_show_title_bar()) || get_tracking_mode_set().empty()) || (!isfinite(left) || !isfinite(top)))
        {
            return nullopt;
        }

        auto rectangle = get_tracking_popup_rectangle();

        if((((left < rectangle.left) || (left >= (rectangle.left + rectangle.width))) || (top < rectangle.top)) || (top >= (rectangle.top + rectangle.height)))
        {
            return nullopt;
        }

        double row_height = rectangle.height / static_cast<double>(get_tracking_mode_set().size());
        double row_top = rectangle.top;

        for(auto mode : TRACKING_ORDER)
        {
            if(get_tracking_mode_set().contains(mode))
            {
                if(top < (row_top + row_height))
                {
                    return mode;
                }

                row_top += row_height;
            }
        }

        return nullopt;
    }

    bool window::get_is_tracking_available(reference_object_type_t mode) const
    {
        const auto &frame_map = get_runtime().frame_map;
        auto found = frame_map.find(get_reference_object_type_name(mode));
        return (found != frame_map.end()) && found->second.has_value();
    }

    set<reference_object_type_t> window::get_available_tracking_mode_set() const
    {
        set<reference_object_type_t> result;

        for(auto mode : get_tracking_mode_set())
        {
            if(get_is_tracking_available(mode))
            {
                result.insert(mode);
            }
        }

        return result;
    }

    void window::close_tracking_popup()
    {
        if(tracking_popup_open)
        {
            tracking_popup_open = false;
            invalidate();
        }
    }

    void window::render_tracking_popup(render_context &context) const
    {
        if((!tracking_popup_open || !get_show_title_bar()) || get_tracking_mode_set().empty())
        {
            return;
        }

        auto rectangle = get_tracking_popup_rectangle();

        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return;
        }

        double row_height = rectangle.height / static_cast<double>(get_tracking_mode_set().size());
        double row_top = rectangle.top;
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());

        for(auto mode : TRACKING_ORDER)
        {
            if(!get_tracking_mode_set().contains(mode))
            {
                continue;
            }

            render_rectangle_t row{rectangle.left, row_top, rectangle.width, row_height};
            bool available = get_is_tracking_available(mode);
            bool hovered = false;

            for(const auto &[hand, pointer] : get_runtime().pointer_map)
            {
                if(pointer.hover && ((pointer.hover->window == get_id()) && (pointer.hover->tracking_mode == mode)))
                {
                    hovered = true;
                }
            }

            if(available && (hovered || (get_reference_object().type == mode)))
            {
                context.fill(row, hovered ? render_style::HOVERED_ITEM_BACKGROUND_COLOR : render_style::SELECTED_ITEM_BACKGROUND_COLOR);
            }

            auto text_rectangle = context.get_inset_rectangle(row, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
            uint32_t foreground = available ? get_title_foreground_color() : render_style::get_disabled_color(get_title_foreground_color());
            context.draw_text(get_reference_object_type_name(mode), get_title_font(), text_rectangle, foreground);
            row_top += row_height;
        }

        context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
        context.pop_clip();
    }

    bool window::get_show_close_button() const
    {
        return show_close_button;
    }

    void window::set_show_close_button(bool value)
    {
        auto change = get_change_guard();

        if(show_close_button != value)
        {
            get_runtime().cancel_title_interaction(*this);
            show_close_button = value;
        }
    }

    bool window::get_movable() const
    {
        return movable;
    }

    void window::set_movable(bool value)
    {
        auto change = get_change_guard();
        movable = value;
    }

    bool window::get_resizable() const
    {
        return resizable;
    }

    void window::set_resizable(bool value)
    {
        auto change = get_change_guard();
        resizable = value;
    }

    double window::get_physical_height() const
    {
        return (get_physical_scale() * static_cast<double>(get_rect().height)) / static_cast<double>(get_rect().width);
    }

    void window::render(render_context &context) const
    {
        double width = static_cast<double>(get_rect().width);
        double height = static_cast<double>(get_rect().height);
        auto body = get_body_rectangle();
        double body_right = body.left + body.width;
        double body_bottom = body.top + body.height;
        double content_top = get_content_top();
        uint32_t foreground = get_title_foreground_color();
        context.push_clip(render_rectangle_t{0.0, 0.0, width, height});

        if(get_rotation_frame_thickness() > 0.0)
        {
            context.fill(render_rectangle_t{0.0, 0.0, width, body.top}, render_style::WINDOW_BACKGROUND_COLOR);
            context.fill(render_rectangle_t{0.0, body_bottom, width, height - body_bottom}, render_style::WINDOW_BACKGROUND_COLOR);
            context.fill(render_rectangle_t{0.0, body.top, body.left, body.height}, render_style::WINDOW_BACKGROUND_COLOR);
            context.fill(render_rectangle_t{body_right, body.top, width - body_right, body.height}, render_style::WINDOW_BACKGROUND_COLOR);
        }

        context.push_clip(body);

        if(get_show_title_bar())
        {
            uint32_t title_background = get_title_background_color();
            auto close_button = get_close_button_rectangle();
            auto tracking_button = get_tracking_button_rectangle();
            double title_left = min(body_right, body.left + render_style::WINDOW_TITLE_LEFT_PADDING);
            double title_right = max(title_left, tracking_button.left);
            double title_height = content_top - body.top;
            context.fill(render_rectangle_t{body.left, body.top, body.width, title_height}, context.is_active(*this) ? title_background : render_style::get_disabled_color(title_background));
            render_rectangle_t title_rectangle{title_left, body.top, title_right - title_left, title_height};
            context.push_clip(title_rectangle);
            context.draw_text(get_title(), get_title_font(), title_rectangle, foreground);
            context.pop_clip();

            if(!get_tracking_mode_set().empty())
            {
                bool hovered = false;

                for(const auto &[hand, pointer] : get_runtime().pointer_map)
                {
                    hovered = hovered || (pointer.hover && ((pointer.hover->window == get_id()) && (pointer.hover->target == interaction_target_t::tracking_button)));
                }

                if(hovered || tracking_popup_open)
                {
                    context.fill(tracking_button, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
                }

                context.draw_text(U"⊕", get_title_font(), tracking_button, foreground, true);
            }

            if(get_show_close_button())
            {
                context.push_clip(close_button);

                if(context.is_close_button_hovered(*this))
                {
                    context.fill(close_button, render_style::CLOSE_BUTTON_HOVER_COLOR);
                }

                context.draw_line(body_right - render_style::WINDOW_CLOSE_ICON_FAR_OFFSET, body.top + render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET, body_right - render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET, body.top + render_style::WINDOW_CLOSE_ICON_FAR_OFFSET, foreground, render_style::WINDOW_CLOSE_ICON_THICKNESS);
                context.draw_line(body_right - render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET, body.top + render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET, body_right - render_style::WINDOW_CLOSE_ICON_FAR_OFFSET, body.top + render_style::WINDOW_CLOSE_ICON_FAR_OFFSET, foreground, render_style::WINDOW_CLOSE_ICON_THICKNESS);
                context.pop_clip();
            }
        }

        context.push_clip(render_rectangle_t{body.left, content_top, body.width, body_bottom - content_top});
        context.render_child_list(*this);
        context.render_overlay_list(*this);
        context.pop_clip();

        if(get_resizable())
        {
            context.draw_line(body_right - render_style::WINDOW_RESIZE_LONG_INNER_OFFSET, body_bottom - render_style::WINDOW_RESIZE_OUTER_OFFSET, body_right - render_style::WINDOW_RESIZE_OUTER_OFFSET, body_bottom - render_style::WINDOW_RESIZE_LONG_INNER_OFFSET, foreground);
            context.draw_line(body_right - render_style::WINDOW_RESIZE_SHORT_INNER_OFFSET, body_bottom - render_style::WINDOW_RESIZE_OUTER_OFFSET, body_right - render_style::WINDOW_RESIZE_OUTER_OFFSET, body_bottom - render_style::WINDOW_RESIZE_SHORT_INNER_OFFSET, foreground);
        }

        context.outline(context.get_inset_rectangle(body, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET), render_style::WINDOW_OUTLINE_COLOR, render_style::WINDOW_OUTLINE_THICKNESS);
        context.pop_clip();
        render_rotation_handle(context);
        context.push_clip(body);
        render_tracking_popup(context);
        context.pop_clip();

        if(context.is_blocked(*this))
        {
            context.fill(render_rectangle_t{0.0, 0.0, width, height}, render_style::BLOCKED_WINDOW_OVERLAY_COLOR);
        }

        context.pop_clip();
    }

    void window::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        container_control::get_property_container(result);
    }

    void window::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        container_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void window::process_property_change(event_data_t &event)
    {
        const auto &key = event.data.get_property<u32string>(U"property");

        if(((((key == U"rect") || (key == U"physical_scale")) || (key == U"reference_object")) || ((key == U"movable") && !get_movable())) || (((key == U"enabled") && !get_enabled()) || ((key == U"visible") && !get_visible())))
        {
            get_runtime().cancel_title_interaction(*this);
        }

        container_control::process_property_change(event);

        if(key == U"title")
        {
            on_title_changed.call(*this, event);
        }

        if(key == U"title_foreground_color")
        {
            on_title_foreground_color_changed.call(*this, event);
        }

        if(key == U"title_background_color")
        {
            on_title_background_color_changed.call(*this, event);
        }

        if(key == U"title_font")
        {
            on_title_font_changed.call(*this, event);
        }

        if(key == U"rotation")
        {
            on_rotation_changed.call(*this, event);
        }

        if(key == U"reference_object")
        {
            on_reference_object_changed.call(*this, event);
        }

        if(key == U"show_title_bar")
        {
            on_show_title_bar_changed.call(*this, event);
        }

        if(key == U"tracking_mode_set")
        {
            on_tracking_mode_set_changed.call(*this, event);
        }

        if(key == U"show_close_button")
        {
            on_show_close_button_changed.call(*this, event);
        }

        if(key == U"movable")
        {
            on_movable_changed.call(*this, event);
        }

        if(key == U"resizable")
        {
            on_resizable_changed.call(*this, event);
        }

        if(key == U"position")
        {
            event_data_t moved{*this, event.data, U"moved"};
            on_moved.call(*this, moved);
        }

        if(key == U"physical_scale")
        {
            event_data_t resized{*this, event.data, U"size_changed"};
            on_size_changed.call(*this, resized);
        }
    }

    bool window::get_is_visual_property(const u32string &key) const
    {
        return (((key != U"position") && (key != U"rotation")) && (key != U"physical_scale")) && ((key != U"reference_object") || tracking_popup_open);
    }

    window::~window()
    {
        try
        {
            get_runtime().close(get_runtime().get_window_by_id(get_id()), "cancel", U"destroy", true);
        }
        catch(...)
        {
        }
    }

    void window::show()
    {
        get_runtime().show(*this);
    }

    void window::hide()
    {
        get_runtime().hide(*this);
    }

    bool window::close(const json &result, bool force)
    {
        get_runtime().close(get_runtime().get_window_by_id(get_id()), result, U"program", force);
        return closed;
    }

    void window::activate()
    {
        get_runtime().activate(get_id());
    }

    std::shared_ptr<dialog_future> window::show_dialog(window &owner_window)
    {
        return get_runtime().show_dialog(*this, owner_window);
    }

    bool window::get_loaded() const
    {
        return loaded;
    }

    bool window::get_closed() const
    {
        return closed;
    }

    bool window::get_dialog_active() const
    {
        return dialog;
    }

    const json &window::get_dialog_result() const
    {
        return dialog_result;
    }

    void window::set_size(uint64_t width, uint64_t height)
    {
        auto rectangle = get_rect();
        rectangle.width = width;
        rectangle.height = height;
        set_rect(rectangle);
    }

    void window::reparent(const reference_object_t &reference, bool keep_world)
    {
        get_runtime().reparent(*this, reference, keep_world);
    }

    std::optional<pose_t> window::get_world_transform() const
    {
        return get_runtime().get_world_pose(*this);
    }

    bool window::get_auxiliary() const
    {
        return internal;
    }

    void window::set_auxiliary(bool value)
    {
        auto change = get_change_guard();

        if(value && !internal)
        {
            get_runtime().cancel_title_interaction(*this);
        }

        internal = value;
        invalidate();
    }
}