#include "window.h"
#include "menubar.h"
#include "drawing_image.h"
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
#include <utility>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <vector>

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
        icon = get_default_icon();
        get_runtime().register_window(*this);
        title_font.size = render_style::WINDOW_TITLE_FONT_SIZE;
        set_background_color(render_style::WINDOW_BACKGROUND_COLOR);
        set_visible(false);
        set_rect(rectangle_t{0u, 0u, render_style::DEFAULT_WINDOW_WIDTH, render_style::DEFAULT_WINDOW_HEIGHT});
    }

    const shared_ptr<menubar> &window::get_menu() const
    {
        return menu;
    }

    void window::set_menu(shared_ptr<menubar> value)
    {
        auto retained_window = weak_from_this().lock();
        get_runtime();

        if(menu == value)
        {
            return;
        }

        REQUIRE(!value || (!value->get_parent() && !value->get_disposed()), error_key_t::control_has_parent);
        REQUIRE(!value || !get_control_list().contains(value->get_name()), error_key_t::duplicate_control_name);
        auto previous = menu;

        if(previous)
        {
            previous->close(false);

            if(menu != previous)
            {
                return;
            }
        }

        if(value)
        {
            value->attach_parent(*this);
        }

        menu = move(value);

        if(previous)
        {
            previous->detach_parent();
        }

        invalidate();
        get_runtime().emit_event(*this, U"menu_changed", on_menu_changed);
    }

    render_rectangle_t window::get_menu_rectangle() const
    {
        auto body = get_body_rectangle();
        double top = get_title_bottom();
        double height = (menu && menu->get_visible()) ? min(static_cast<double>(menu->get_row_height()), max(0.0, (body.top + body.height) - top)) : 0.0;
        return {body.left, top, body.width, height};
    }

    double window::get_content_top() const
    {
        auto rectangle = get_menu_rectangle();
        return rectangle.top + rectangle.height;
    }

    vector<control *> window::get_child_list() const
    {
        auto result = container_control::get_child_list();

        if(menu)
        {
            result.push_back(menu.get());
        }

        return result;
    }

    vector<control *> window::get_active_child_list() const
    {
        return get_child_list();
    }

    bool window::contains_child(const control &child) const
    {
        return (menu.get() == &child) || container_control::contains_child(child);
    }

    bool window::contains_child(const u32string &child_name) const
    {
        return (menu && (menu->get_name() == child_name)) || container_control::contains_child(child_name);
    }

    size_t window::get_child_count() const
    {
        return get_control_list().get_size() + (menu ? size_t{1u} : size_t{0u});
    }

    control &window::get_child(size_t index) const
    {
        if(menu && (index == get_control_list().get_size()))
        {
            return *menu;
        }

        return container_control::get_child(index);
    }

    control &window::get_child(const u32string &child_name) const
    {
        if(menu && (menu->get_name() == child_name))
        {
            return *menu;
        }

        return container_control::get_child(child_name);
    }

    size_t window::get_child_index(const control &child) const
    {
        return (menu.get() == &child) ? get_control_list().get_size() : container_control::get_child_index(child);
    }

    void window::insert_child(size_t index, control &child, const u32string &text)
    {
        if(auto bar = dynamic_cast<menubar *>(&child))
        {
            auto retained = dynamic_pointer_cast<menubar>(bar->weak_from_this().lock());
            REQUIRE(retained != nullptr, error_key_t::control_required);
            set_menu(move(retained));
            return;
        }

        REQUIRE(!menu || (menu->get_name() != child.get_name()), error_key_t::duplicate_control_name);
        container_control::insert_child(min(index, get_control_list().get_size()), child, text);
    }

    void window::insert_child(size_t index, shared_ptr<control> child, const u32string &text)
    {
        if(auto bar = dynamic_pointer_cast<menubar>(child))
        {
            set_menu(move(bar));
            return;
        }

        REQUIRE(child != nullptr, error_key_t::control_required);
        REQUIRE(!menu || (menu->get_name() != child->get_name()), error_key_t::duplicate_control_name);
        container_control::insert_child(min(index, get_control_list().get_size()), move(child), text);
    }

    shared_ptr<control> window::remove_child(control &child)
    {
        if(menu.get() == &child)
        {
            auto retained = menu;
            set_menu(nullptr);
            return retained;
        }

        return container_control::remove_child(child);
    }

    void window::clear_child_list()
    {
        set_menu(nullptr);
        container_control::clear_child_list();
    }

    optional<rectangle_t> window::get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const
    {
        if(menu.get() == &child)
        {
            auto bounds = get_menu_rectangle();
            return rectangle_t{static_cast<uint64_t>(bounds.left), static_cast<uint64_t>(bounds.top), static_cast<uint64_t>(bounds.width), static_cast<uint64_t>(bounds.height)};
        }

        return container_control::get_managed_child_rectangle(child, rectangle);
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

    shared_ptr<const drawing_image> window::get_default_icon()
    {
        static const shared_ptr<const drawing_image> DEFAULT_ICON = []()
        {
            constexpr size_t EXTENT = 32u;
            constexpr size_t PIXEL_BYTES = 4u;
            constexpr size_t BORDER = 3u;
            constexpr size_t TITLE_BOTTOM = 10u;
            constexpr size_t CELL_FIRST_LEFT = 8u;
            constexpr size_t CELL_SECOND_LEFT = 18u;
            constexpr size_t CELL_WIDTH = 6u;
            constexpr size_t CELL_FIRST_TOP = 14u;
            constexpr size_t CELL_SECOND_TOP = 21u;
            constexpr size_t CELL_HEIGHT = 4u;
            constexpr uint32_t FRAME_COLOR = 0x78b9ffffu;
            constexpr uint32_t TITLE_COLOR = 0x296cc5ffu;
            constexpr uint32_t BODY_COLOR = 0x15334fffu;
            constexpr uint32_t CELL_COLOR = 0xeaf5ffffu;
            vector<uint8_t> pixel((EXTENT * EXTENT) * PIXEL_BYTES, uint8_t{0u});

            for(size_t y = BORDER;y < (EXTENT - BORDER);y++)
            {
                for(size_t x = BORDER;x < (EXTENT - BORDER);x++)
                {
                    bool frame = (((x == BORDER) || (y == BORDER)) || (x == ((EXTENT - BORDER) - 1u))) || (y == ((EXTENT - BORDER) - 1u));
                    bool cell = (((x >= CELL_FIRST_LEFT) && (x < (CELL_FIRST_LEFT + CELL_WIDTH))) || ((x >= CELL_SECOND_LEFT) && (x < (CELL_SECOND_LEFT + CELL_WIDTH)))) && (((y >= CELL_FIRST_TOP) && (y < (CELL_FIRST_TOP + CELL_HEIGHT))) || ((y >= CELL_SECOND_TOP) && (y < (CELL_SECOND_TOP + CELL_HEIGHT))));
                    uint32_t color = frame ? FRAME_COLOR : ((y < TITLE_BOTTOM) ? TITLE_COLOR : (cell ? CELL_COLOR : BODY_COLOR));
                    size_t offset = ((y * EXTENT) + x) * PIXEL_BYTES;
                    pixel[offset] = static_cast<uint8_t>(color >> 24u);
                    pixel[offset + 1u] = static_cast<uint8_t>(color >> 16u);
                    pixel[offset + 2u] = static_cast<uint8_t>(color >> 8u);
                    pixel[offset + 3u] = static_cast<uint8_t>(color);
                }
            }

            return make_shared<drawing_image>(EXTENT, EXTENT, move(pixel));
        }();

        return DEFAULT_ICON;
    }

    const shared_ptr<const drawing_image> &window::get_icon() const
    {
        return icon;
    }

    void window::set_icon(shared_ptr<const drawing_image> value)
    {
        get_runtime();

        if(icon == value)
        {
            return;
        }

        icon = std::move(value);
        invalidate();
        event_data_t event{*this, {}, U"icon_changed"};
        on_icon_changed.call(*this, event);
    }

    double window::get_physical_scale() const
    {
        return physical_scale;
    }

    void window::set_physical_scale(double value)
    {
        auto change = get_change_guard();
        REQUIRE(isfinite(value) && (value > 0.0), error_key_t::physical_scale_invalid);
        double width = (static_cast<double>(get_rect().width) / render_style::LOGICAL_PIXELS_PER_METER) * value;
        double height = (static_cast<double>(get_rect().height) / render_style::LOGICAL_PIXELS_PER_METER) * value;
        REQUIRE((isfinite(width) && (width > 0.0)) && (isfinite(height) && (height > 0.0)), error_key_t::physical_scale_invalid);
        REQUIRE((curvature * width) < (2.0 * numbers::pi_v<double>), error_key_t::curvature_invalid);
        physical_scale = value;
        physical_scale_configured = true;
    }

    double window::get_curvature() const
    {
        return curvature;
    }

    void window::set_curvature(double value)
    {
        auto change = get_change_guard();
        REQUIRE((isfinite(value) && (value >= 0.0)) && ((value * get_physical_width()) < (2.0 * numbers::pi_v<double>)), error_key_t::curvature_invalid);
        curvature = value;
    }

    startup_position_t window::get_startup_position() const
    {
        return startup_position;
    }

    void window::set_startup_position(startup_position_t value)
    {
        REQUIRE((value == startup_position_t::none) || (value == startup_position_t::center), error_key_t::property_type_mismatch, "startup_position");
        auto change = get_change_guard();
        startup_position = value;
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
        if((!get_movable() || get_auxiliary()) || ((static_cast<double>(get_rect().width) < (ROTATION_HANDLE_MINIMUM_SIZE)) || (static_cast<double>(get_rect().height) < (ROTATION_HANDLE_MINIMUM_SIZE))))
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

    double window::get_title_bottom() const
    {
        auto body = get_body_rectangle();
        return body.top + (get_show_title_bar() ? min(render_style::WINDOW_TITLE_HEIGHT, body.height) : 0.0);
    }

    render_rectangle_t window::get_close_button_rectangle() const
    {
        auto body = get_body_rectangle();
        double width = get_show_close_button() ? min(body.width, render_style::WINDOW_CLOSE_BUTTON_WIDTH) : 0.0;
        return {(body.left + body.width) - width, body.top, width, get_title_bottom() - body.top};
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
        double handle_width = (direction.x == 0.0) ? min(HANDLE_LENGTH, width - ((thickness + (BAR_GAP)) * 2.0)) : thickness;
        double handle_height = (direction.y == 0.0) ? min(HANDLE_LENGTH, height - ((thickness + (BAR_GAP)) * 2.0)) : thickness;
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
            context.outline(context.get_inset_rectangle(rectangle, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET), render_style::WINDOW_BACKGROUND_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
        }

        auto body = get_body_rectangle();
        double label_top = ((body.top + body.height) - (ROTATION_AXIS_LABEL_HEIGHT)) - (ROTATION_AXIS_LABEL_INSET);

        if((preview_first && preview_second) && ((body.width >= ((ROTATION_AXIS_LABEL_WIDTH) + ((ROTATION_AXIS_LABEL_INSET) * 2.0))) && (label_top >= get_content_top())))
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

            render_rectangle_t label_rectangle{body.left + ((body.width - (ROTATION_AXIS_LABEL_WIDTH)) * 0.5), label_top, ROTATION_AXIS_LABEL_WIDTH, ROTATION_AXIS_LABEL_HEIGHT};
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
        return {right - width, body.top, width, get_title_bottom() - body.top};
    }

    render_rectangle_t window::get_tracking_popup_rectangle() const
    {
        auto body = get_body_rectangle();
        auto button = get_tracking_button_rectangle();
        double width = min(render_style::WINDOW_TRACKING_POPUP_WIDTH, body.width);
        double top = get_title_bottom();
        double height = min(static_cast<double>(get_tracking_mode_set().size()) * (render_style::WINDOW_TRACKING_ROW_HEIGHT), max(0.0, (body.top + body.height) - top));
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

        context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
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

        if(!value)
        {
            auto &runtime = get_runtime();
            vector<u32string> hand_list;

            for(const auto &[hand, pointer] : runtime.pointer_map)
            {
                if((pointer.capture && (pointer.capture->window == get_id())) && (pointer.capture->target == interaction_target_t::resize))
                {
                    hand_list.push_back(hand);
                }
            }

            for(const auto &hand : hand_list)
            {
                auto found = runtime.pointer_map.find(hand);

                if((found != runtime.pointer_map.end()) && ((found->second.capture && (found->second.capture->window == get_id())) && (found->second.capture->target == interaction_target_t::resize)))
                {
                    runtime.release(hand, true);
                }
            }
        }
    }

    bool window::get_curvature_adjustable() const
    {
        return curvature_adjustable;
    }

    void window::set_curvature_adjustable(bool value)
    {
        auto change = get_change_guard();
        curvature_adjustable = value;
    }

    double window::get_physical_width() const
    {
        return (static_cast<double>(get_rect().width) / render_style::LOGICAL_PIXELS_PER_METER) * physical_scale;
    }

    double window::get_physical_height() const
    {
        return (static_cast<double>(get_rect().height) / render_style::LOGICAL_PIXELS_PER_METER) * physical_scale;
    }

    void window::render_corner_handle(render_context &context, bool right) const
    {
        auto body = get_body_rectangle();
        double bottom = body.top + body.height;
        double edge = right ? (body.left + body.width) : body.left;
        double direction = right ? -1.0 : 1.0;
        auto target = right ? interaction_target_t::resize : interaction_target_t::curvature_adjust;
        bool hovered = false;
        bool selected = false;

        for(const auto &[hand, pointer] : get_runtime().pointer_map)
        {
            selected = selected || (pointer.capture && ((pointer.capture->window == get_id()) && (pointer.capture->target == target)));
            hovered = hovered || (pointer.hover && (((pointer.hover->window == get_id()) && (pointer.hover->target == target)) && !pointer.hover->blocked));
        }

        if(selected || hovered)
        {
            double width = min(body.width, render_style::WINDOW_RESIZE_HIT_SIZE);
            double height = min(body.height, render_style::WINDOW_RESIZE_HIT_SIZE);
            context.fill(render_rectangle_t{right ? (edge - width) : edge, bottom - height, width, height}, selected ? render_style::SELECTED_ITEM_BACKGROUND_COLOR : render_style::HOVERED_ITEM_BACKGROUND_COLOR);
        }

        uint32_t foreground = selected ? render_style::FOCUSED_OUTLINE_COLOR : (hovered ? render_style::HOVERED_OUTLINE_COLOR : get_title_foreground_color());
        double thickness = (hovered && !selected) ? render_style::WINDOW_CLOSE_ICON_THICKNESS : render_style::FOCUSED_OUTLINE_THICKNESS;
        double outer = render_style::WINDOW_RESIZE_OUTER_OFFSET;
        double long_inner = render_style::WINDOW_RESIZE_LONG_INNER_OFFSET;
        double short_inner = render_style::WINDOW_RESIZE_SHORT_INNER_OFFSET;
        context.draw_line(edge + (direction * long_inner), bottom - outer, edge + (direction * outer), bottom - long_inner, foreground, thickness);
        context.draw_line(edge + (direction * short_inner), bottom - outer, edge + (direction * outer), bottom - short_inner, foreground, thickness);
    }

    void window::render_window_frame(render_context &context, bool spatial_handle) const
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
            double title_left = min(body_right, body.left + (render_style::WINDOW_TITLE_LEFT_PADDING));
            double title_right = max(title_left, tracking_button.left);
            double title_height = get_title_bottom() - body.top;
            context.fill(render_rectangle_t{body.left, body.top, body.width, title_height}, context.is_active(*this) ? title_background : render_style::get_disabled_color(title_background));

            if(icon && ((title_right > title_left) && (title_height > 0.0)))
            {
                double source_width = static_cast<double>(icon->get_width());
                double source_height = static_cast<double>(icon->get_height());
                double icon_width = min(render_style::WINDOW_TITLE_ICON_SIZE, title_right - title_left);
                double icon_height = min(render_style::WINDOW_TITLE_ICON_SIZE, title_height);
                double scale = min(icon_width / source_width, icon_height / source_height);
                render_rectangle_t icon_rectangle{title_left, body.top + ((title_height - (source_height * scale)) * 0.5), source_width * scale, source_height * scale};
                context.draw_image(*icon, icon_rectangle);
                title_left = min(title_right, (title_left + icon_rectangle.width) + render_style::WINDOW_TITLE_ICON_GAP);
            }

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

                context.draw_line(body_right - (render_style::WINDOW_CLOSE_ICON_FAR_OFFSET), body.top + (render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET), body_right - (render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET), body.top + (render_style::WINDOW_CLOSE_ICON_FAR_OFFSET), foreground, render_style::WINDOW_CLOSE_ICON_THICKNESS);
                context.draw_line(body_right - (render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET), body.top + (render_style::WINDOW_CLOSE_ICON_NEAR_OFFSET), body_right - (render_style::WINDOW_CLOSE_ICON_FAR_OFFSET), body.top + (render_style::WINDOW_CLOSE_ICON_FAR_OFFSET), foreground, render_style::WINDOW_CLOSE_ICON_THICKNESS);
                context.pop_clip();
            }
        }

        if(menu && menu->get_visible())
        {
            menu->render(context);
        }

        context.push_clip(render_rectangle_t{body.left, content_top, body.width, body_bottom - content_top});
        context.render_child_list(*this);
        context.render_overlay_list(*this);
        context.pop_clip();

        if(get_resizable())
        {
            render_corner_handle(context, true);
        }

        if(get_curvature_adjustable())
        {
            render_corner_handle(context, false);
        }

        context.outline(context.get_inset_rectangle(body, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET), render_style::WINDOW_OUTLINE_COLOR, render_style::WINDOW_OUTLINE_THICKNESS);
        context.pop_clip();

        if(spatial_handle)
        {
            render_rotation_handle(context);
        }

        context.push_clip(body);
        render_tracking_popup(context);

        if(menu && menu->get_visible())
        {
            menu->render_overlay(context);
        }

        context.pop_clip();

        if(context.is_blocked(*this))
        {
            context.fill(render_rectangle_t{0.0, 0.0, width, height}, render_style::BLOCKED_WINDOW_OVERLAY_COLOR);
        }

        context.pop_clip();
    }

    void window::render(render_context &context) const
    {
        render_window_frame(context, true);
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

        if(menu && (((key == U"rect") || (key == U"show_title_bar")) || (((key == U"visible") && !get_visible()) || ((key == U"enabled") && !get_enabled()))))
        {
            menu->close(false);
        }

        if((key == U"curvature_adjustable") && !get_curvature_adjustable())
        {
            auto &runtime = get_runtime();
            vector<u32string> hand_list;

            for(const auto &[hand, pointer] : runtime.pointer_map)
            {
                hand_list.push_back(hand);
            }

            for(const auto &hand : hand_list)
            {
                auto found = runtime.pointer_map.find(hand);

                if(found == runtime.pointer_map.end())
                {
                    continue;
                }

                if(found->second.last_curvature_window == get_id())
                {
                    found->second.last_curvature_window = 0u;
                }

                if((found->second.capture && (found->second.capture->window == get_id())) && (found->second.capture->target == interaction_target_t::curvature_adjust))
                {
                    runtime.release(hand, true);
                }

                found = runtime.pointer_map.find(hand);

                if((found != runtime.pointer_map.end()) && ((found->second.hover && (found->second.hover->window == get_id())) && (found->second.hover->target == interaction_target_t::curvature_adjust)))
                {
                    runtime.clear_hover(hand);
                }
            }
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

        if(key == U"startup_position")
        {
            on_startup_position_changed.call(*this, event);
        }

        if(key == U"curvature_adjustable")
        {
            on_curvature_adjustable_changed.call(*this, event);
        }

        if(key == U"curvature")
        {
            on_curvature_changed.call(*this, event);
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
        return ((((key != U"position") && (key != U"rotation")) && (key != U"physical_scale")) && (key != U"curvature")) && ((key != U"reference_object") || tracking_popup_open);
    }

    window::~window()
    {
        if(!get_has_runtime())
        {
            if(menu)
            {
                menu->detach_parent();
            }

            return;
        }

        try
        {
            get_runtime().close(get_runtime().get_window_by_id(get_id()), "cancel", U"destroy", true);
        }
        catch(...)
        {
        }

        auto previous = move(menu);

        if(previous)
        {
            try
            {
                previous->close(false);
            }
            catch(...)
            {
            }

            try
            {
                previous->detach_parent();
            }
            catch(...)
            {
            }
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

    void window::set_rect(const rectangle_t &value)
    {
        auto change = get_change_guard();
        double width = (static_cast<double>(value.width) / render_style::LOGICAL_PIXELS_PER_METER) * physical_scale;
        double height = (static_cast<double>(value.height) / render_style::LOGICAL_PIXELS_PER_METER) * physical_scale;
        REQUIRE(isfinite(width) && isfinite(height), error_key_t::physical_scale_invalid);
        REQUIRE((curvature * width) < (2.0 * numbers::pi_v<double>), error_key_t::curvature_invalid);
        container_control::set_rect(value);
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