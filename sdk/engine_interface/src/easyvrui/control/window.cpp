#include "window.h"
#include "easyvrui/common/require.h"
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
#include <exception>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <vector>

namespace easyvrui
{
    using namespace std;

    void window::set_orientation(const quat_t &value)
    {
        set_transform(pose_t{position, value});
    }

    void window::set_transform(const pose_t &value)
    {
        auto retained = get_retained_owner();
        REQUIRE((isfinite(value.position.x) && isfinite(value.position.y)) && isfinite(value.position.z), error_key_t::position_invalid);
        auto normalized = value.rotation.get_normalized();
        auto angle = normalized.get_euler_angle_vector();
        auto previous_position = position;
        auto previous_rotation = rotation;
        position = value.position;
        orientation = normalized;
        rotation = angle;
        auto current_position = position;
        auto current_rotation = rotation;
        auto event = notify_property_changed(U"position", previous_position, current_position, nullptr, false);

        if(event)
        {
            event_args_t moved;
            on_moved.call(*this, moved);
        }

        notify_property_changed(U"rotation", previous_rotation, current_rotation, &on_rotation_changed, false);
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

    void window::notify_menu_changed(const shared_ptr<menubar> &previous)
    {
        exception_ptr error;

        if(previous)
        {
            try
            {
                previous->close(false);
            }
            catch(...)
            {
                error = current_exception();
            }
        }

        try
        {
            invalidate();
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        try
        {
            get_runtime().emit_event(*this, control_input_type_t::none, on_menu_changed);
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        if(error)
        {
            rethrow_exception(error);
        }
    }

    void window::set_menu(shared_ptr<menubar> value)
    {
        auto retained_window = get_retained_owner();

        if(menu == value)
        {
            return;
        }

        if(value)
        {
            REQUIRE(value->owner_runtime == owner_runtime, error_key_t::client_mismatch);
            REQUIRE(!value->get_disposed() && !get_disposed(), error_key_t::object_disposed);
            REQUIRE(value->get_parent() == nullptr, error_key_t::control_has_parent);
            auto ancestor = static_cast<control_base *>(this);

            while(ancestor != nullptr)
            {
                REQUIRE(ancestor != value.get(), error_key_t::cyclic_control_hierarchy);
                ancestor = ancestor->get_parent();
            }

            auto &list = get_control_list();
            REQUIRE(!list.contains(value->get_name()) || (&list.get_control(value->get_name()) == menu.get()), error_key_t::duplicate_control_name);

            if(value->get_visible())
            {
                validate_menu_height(value->get_row_height());
            }
        }

        exception_ptr error;
        auto previous = menu;

        if(previous)
        {
            uint64_t expected_revision = menu_revision + uint64_t{1u};

            try
            {
                get_control_list().remove(*previous);
            }
            catch(...)
            {
                error = current_exception();
            }

            if((menu_revision != expected_revision) || menu)
            {
                if(error)
                {
                    rethrow_exception(error);
                }

                return;
            }
        }

        if(value)
        {
            try
            {
                get_control_list().add(move(value));
            }
            catch(...)
            {
                if(!error)
                {
                    error = current_exception();
                }
            }
        }

        if(error)
        {
            rethrow_exception(error);
        }
    }

    void window::refresh_layout()
    {
        container_control::refresh_layout();
        get_runtime().cancel_title_interaction(*this);

        if(menu)
        {
            menu->close(false);
        }
    }

    render_rectangle_t window::get_menu_rectangle() const
    {
        auto body = get_body_rectangle();
        double top = get_title_bottom();
        double height = static_cast<double>(get_menu_height());
        return {body.left, top, body.width, height};
    }

    render_rectangle_t window::get_client_rectangle() const
    {
        const auto &client = get_rect();
        return {get_rotation_frame_thickness(), get_title_bottom() + static_cast<double>(get_menu_height()), static_cast<double>(client.width), static_cast<double>(client.height)};
    }

    double window::get_content_top() const
    {
        return get_client_rectangle().top;
    }

    void window::validate_control(const control &item) const
    {
        container_control::validate_control(item);
        REQUIRE((dynamic_cast<const menubar *>(&item) == nullptr) || (!menu || !get_control_list().contains(*menu)), error_key_t::control_has_parent);

        if(auto bar = dynamic_cast<const menubar *>(&item); bar && bar->get_visible())
        {
            validate_menu_height(bar->get_row_height());
        }
    }

    void window::notify_control_added(control &item, size_t index)
    {
        exception_ptr error;

        if(auto bar = dynamic_cast<menubar *>(&item))
        {
            auto previous = move(menu);
            menu = dynamic_pointer_cast<menubar>(bar->weak_from_this().lock());

            if(!menu)
            {
                menu = shared_ptr<menubar>(shared_ptr<menubar>{}, bar);
            }

            menu_revision++;

            try
            {
                notify_menu_changed(previous);
            }
            catch(...)
            {
                error = current_exception();
            }
        }

        try
        {
            container_control::notify_control_added(item, index);
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        if(error)
        {
            rethrow_exception(error);
        }
    }

    void window::notify_control_removed(control &item, size_t index)
    {
        exception_ptr error;

        if((menu.get() == &item) && !get_control_list().contains(item))
        {
            auto previous = move(menu);
            menu_revision++;

            try
            {
                notify_menu_changed(previous);
            }
            catch(...)
            {
                error = current_exception();
            }
        }

        try
        {
            container_control::notify_control_removed(item, index);
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        if(error)
        {
            rethrow_exception(error);
        }
    }

    void window::notify_control_list_cleared()
    {
        if(menu)
        {
            auto previous = move(menu);
            menu_revision++;
            notify_menu_changed(previous);
        }
    }

    optional<rectangle_t> window::get_managed_control_rectangle(const control &item, const rectangle_t &rectangle) const
    {
        if(menu.get() == &item)
        {
            auto bounds = get_menu_rectangle();
            return rectangle_t{static_cast<uint64_t>(bounds.left), static_cast<uint64_t>(bounds.top), static_cast<uint64_t>(bounds.width), static_cast<uint64_t>(bounds.height)};
        }

        auto client = get_client_rectangle();
        auto local = container_control::get_managed_control_rectangle(item, rectangle).value_or(item.get_rect());
        local.left = ui_runtime::get_coordinate_sum(local.left, static_cast<uint64_t>(client.left));
        local.top = ui_runtime::get_coordinate_sum(local.top, static_cast<uint64_t>(client.top));
        return local;
    }

    const u32string &window::get_title() const
    {
        return title;
    }

    void window::set_visible(bool value)
    {
        auto retained = get_retained_owner();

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
        auto retained = get_retained_owner();

        if(title == value)
        {
            return;
        }

        auto previous = title;
        title = value;
        notify_property_changed(U"title", previous, title, &on_title_changed, true);
    }

    uint32_t window::get_title_foreground_color() const
    {
        return title_foreground_color;
    }

    void window::set_title_foreground_color(uint32_t value)
    {
        auto retained = get_retained_owner();

        if(title_foreground_color == value)
        {
            return;
        }

        auto previous = title_foreground_color;
        title_foreground_color = value;
        notify_property_changed(U"title_foreground_color", previous, title_foreground_color, &on_title_foreground_color_changed, true);
    }

    uint32_t window::get_title_background_color() const
    {
        return title_background_color;
    }

    void window::set_title_background_color(uint32_t value)
    {
        auto retained = get_retained_owner();

        if(title_background_color == value)
        {
            return;
        }

        auto previous = title_background_color;
        title_background_color = value;
        notify_property_changed(U"title_background_color", previous, title_background_color, &on_title_background_color_changed, true);
    }

    const font_t &window::get_title_font() const
    {
        return title_font;
    }

    void window::set_title_font(const font_t &value)
    {
        auto retained = get_retained_owner();
        REQUIRE(!value.family.empty() && (value.family.find(U'\0') == u32string::npos), error_key_t::title_font_family_invalid);
        REQUIRE(value.size > 0u, error_key_t::title_font_size_invalid);

        if(title_font == value)
        {
            return;
        }

        auto previous = title_font;
        title_font = value;
        notify_property_changed(U"title_font", previous, title_font, &on_title_font_changed, true);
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
        auto retained = get_retained_owner();

        if(icon == value)
        {
            return;
        }

        icon = std::move(value);
        invalidate();
        get_runtime().emit_event(*this, control_input_type_t::none, on_icon_changed);
    }

    double window::get_physical_scale() const
    {
        return physical_scale;
    }

    void window::set_physical_scale(double value)
    {
        auto retained = get_retained_owner();
        REQUIRE(isfinite(value) && (value > 0.0), error_key_t::physical_scale_invalid);
        validate_surface_size(get_surface_rectangle(), value);
        physical_scale_configured = true;

        if(physical_scale == value)
        {
            return;
        }

        auto previous = physical_scale;
        physical_scale = value;
        get_runtime().cancel_window_gesture(*this, interaction_target_t::resize);
        get_runtime().cancel_title_interaction(*this);
        auto event = notify_property_changed(U"physical_scale", previous, physical_scale, nullptr, false);

        if(event)
        {
            event_args_t resized;
            on_size_changed.call(*this, resized);
        }
    }

    double window::get_curvature() const
    {
        return curvature;
    }

    void window::set_curvature(double value)
    {
        auto retained = get_retained_owner();
        REQUIRE((isfinite(value) && (value >= 0.0)) && ((value * get_physical_width()) < (2.0 * numbers::pi_v<double>)), error_key_t::curvature_invalid);

        if(curvature == value)
        {
            return;
        }

        auto previous = curvature;
        curvature = value;
        notify_property_changed(U"curvature", previous, curvature, &on_curvature_changed, false);
    }

    startup_position_t window::get_startup_position() const
    {
        return startup_position;
    }

    void window::set_startup_position(startup_position_t value)
    {
        auto retained = get_retained_owner();
        REQUIRE((value == startup_position_t::none) || (value == startup_position_t::center), error_key_t::property_type_mismatch, "startup_position");

        if(startup_position == value)
        {
            return;
        }

        auto previous = startup_position;
        startup_position = value;
        notify_property_changed(U"startup_position", previous, startup_position, &on_startup_position_changed, true);
    }

    const vec3_t &window::get_position() const
    {
        return position;
    }

    void window::set_position(const vec3_t &value)
    {
        auto retained = get_retained_owner();
        REQUIRE((isfinite(value.x) && isfinite(value.y)) && isfinite(value.z), error_key_t::position_invalid);

        if(position == value)
        {
            return;
        }

        auto previous = position;
        position = value;
        auto event = notify_property_changed(U"position", previous, position, nullptr, false);

        if(event)
        {
            event_args_t moved;
            on_moved.call(*this, moved);
        }
    }

    const vec3_t &window::get_rotation() const
    {
        return rotation;
    }

    void window::set_rotation(const vec3_t &value)
    {
        auto retained = get_retained_owner();
        REQUIRE((isfinite(value.x) && isfinite(value.y)) && isfinite(value.z), error_key_t::rotation_invalid);

        if(rotation == value)
        {
            return;
        }

        auto previous = rotation;
        orientation = quat_t::create_from_euler(value);
        rotation = value;
        notify_property_changed(U"rotation", previous, rotation, &on_rotation_changed, false);
    }

    reference_object_t window::get_reference_object() const
    {
        return reference_object;
    }

    void window::set_reference_object(reference_object_t value)
    {
        auto retained = get_retained_owner();
        REQUIRE(!get_reference_object_name(value).empty(), error_key_t::invalid_reference_object);

        if(reference_object == value)
        {
            if(!get_auxiliary())
            {
                get_runtime().clear_reference_pose(*this);
            }

            return;
        }

        auto previous = reference_object;
        bool redraw = tracking_popup_open;
        reference_object = value;

        if(!get_auxiliary())
        {
            get_runtime().clear_reference_pose(*this);
        }

        get_runtime().cancel_window_gesture(*this, interaction_target_t::resize);
        get_runtime().cancel_title_interaction(*this);
        notify_property_changed(U"reference_object", previous, reference_object, &on_reference_object_changed, redraw);
    }

    bool window::get_show_title_bar() const
    {
        return show_title_bar;
    }

    void window::set_show_title_bar(bool value)
    {
        auto retained = get_retained_owner();

        if(show_title_bar == value)
        {
            return;
        }

        validate_surface_size(get_surface_rectangle(get_rect(), get_rotation_frame_thickness() > 0.0, value, get_menu_height()), physical_scale);
        auto previous = show_title_bar;
        show_title_bar = value;

        if(!value)
        {
            get_runtime().cancel_title_interaction(*this);
        }

        if(menu)
        {
            menu->close(false);
        }

        refresh_layout();
        notify_property_changed(U"show_title_bar", previous, show_title_bar, &on_show_title_bar_changed);
    }

    bool window::get_show_border() const
    {
        return show_border;
    }

    void window::set_show_border(bool value)
    {
        if(show_border == value)
        {
            return;
        }

        show_border = value;
        notify_property_changed(U"show_border", true, &on_show_border_changed);
    }

    const set<reference_object_t> &window::get_tracking_mode_set() const
    {
        return tracking_mode_set;
    }

    void window::set_tracking_mode_set(const set<reference_object_t> &value)
    {
        auto retained = get_retained_owner();

        for(auto mode : value)
        {
            REQUIRE(find(TRACKING_ORDER.begin(), TRACKING_ORDER.end(), mode) != TRACKING_ORDER.end(), error_key_t::invalid_reference_object);
        }

        if(tracking_mode_set == value)
        {
            return;
        }

        auto previous = tracking_mode_set;
        tracking_mode_set = value;
        get_runtime().cancel_title_interaction(*this);
        notify_property_changed(U"tracking_mode_set", previous, tracking_mode_set, &on_tracking_mode_set_changed);
    }

    double window::get_rotation_frame_thickness() const
    {
        if((!get_rotatable() && !get_resizable()) || get_auxiliary())
        {
            return 0.0;
        }

        return FRAME_THICKNESS;
    }

    uint64_t window::get_menu_height() const
    {
        return (menu && menu->get_visible()) ? menu->get_row_height() : 0u;
    }

    rectangle_t window::get_surface_rectangle(const rectangle_t &client, bool framed, bool titled, uint64_t menu_height) const
    {
        uint64_t border = framed ? (static_cast<uint64_t>(FRAME_THICKNESS) * 2u) : 0u;
        uint64_t title_height = titled ? static_cast<uint64_t>(render_style::WINDOW_TITLE_HEIGHT) : 0u;
        uint64_t limit = numeric_limits<uint64_t>::max() - (border + title_height);
        REQUIRE((client.width <= (numeric_limits<uint64_t>::max() - border)) && ((menu_height <= limit) && (client.height <= (limit - menu_height))), error_key_t::physical_scale_invalid);
        return {0u, 0u, client.width + border, ((client.height + border) + title_height) + menu_height};
    }

    rectangle_t window::get_surface_rectangle() const
    {
        return get_surface_rectangle(get_rect(), get_rotation_frame_thickness() > 0.0, get_show_title_bar(), get_menu_height());
    }

    void window::validate_surface_size(const rectangle_t &surface, double scale) const
    {
        double width = (static_cast<double>(surface.width) / render_style::LOGICAL_PIXELS_PER_METER) * scale;
        double height = (static_cast<double>(surface.height) / render_style::LOGICAL_PIXELS_PER_METER) * scale;
        REQUIRE((isfinite(width) && (width > 0.0)) && (isfinite(height) && (height > 0.0)), error_key_t::physical_scale_invalid);
        REQUIRE((curvature * width) < (2.0 * numbers::pi_v<double>), error_key_t::curvature_invalid);
    }

    void window::validate_menu_height(uint64_t value) const
    {
        validate_surface_size(get_surface_rectangle(get_rect(), get_rotation_frame_thickness() > 0.0, get_show_title_bar(), value), physical_scale);
    }

    render_rectangle_t window::get_body_rectangle() const
    {
        double thickness = get_rotation_frame_thickness();
        auto surface = get_surface_rectangle();
        return {thickness, thickness, static_cast<double>(get_rect().width), static_cast<double>(surface.height) - (thickness * 2.0)};
    }

    double window::get_title_bottom() const
    {
        return get_rotation_frame_thickness() + (get_show_title_bar() ? render_style::WINDOW_TITLE_HEIGHT : 0.0);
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

        auto surface = get_surface_rectangle();
        double width = static_cast<double>(surface.width);
        double height = static_cast<double>(surface.height);
        const auto &direction = ROTATION_HANDLE_DIRECTION_LIST[index];
        double handle_width = (direction.x == 0.0) ? clamp(width - ((thickness + BAR_GAP) * 2.0), 1.0, HANDLE_LENGTH) : thickness;
        double handle_height = (direction.y == 0.0) ? clamp(height - ((thickness + BAR_GAP) * 2.0), 1.0, HANDLE_LENGTH) : thickness;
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

            if((!pointer.capture || (pointer.capture->window != get_id())) || (((pointer.capture->target != interaction_target_t::rotate) && (pointer.capture->target != interaction_target_t::resize)) || (!pointer.capture->rotation_handle || ((*pointer.capture->rotation_handle) >= ROTATION_HANDLE_COUNT))))
            {
                continue;
            }

            size_t first = *pointer.capture->rotation_handle;
            selected[first] = true;

            if(pointer.capture->target == interaction_target_t::resize)
            {
                continue;
            }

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

    optional<reference_object_t> window::get_tracking_mode_at(double left, double top) const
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

    bool window::get_is_tracking_available(reference_object_t mode) const
    {
        const auto &frame_map = get_runtime().frame_map;
        auto found = frame_map.find(get_reference_object_name(mode));
        return (found != frame_map.end()) && found->second.has_value();
    }

    set<reference_object_t> window::get_available_tracking_mode_set() const
    {
        set<reference_object_t> result;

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

            if(available && (hovered || (get_reference_object() == mode)))
            {
                context.fill(row, hovered ? render_style::HOVERED_ITEM_BACKGROUND_COLOR : render_style::SELECTED_ITEM_BACKGROUND_COLOR);
            }

            auto text_rectangle = context.get_inset_rectangle(row, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
            uint32_t foreground = available ? get_title_foreground_color() : render_style::get_disabled_color(get_title_foreground_color());
            context.draw_text(get_reference_object_name(mode), get_title_font(), text_rectangle, foreground);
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
        auto retained = get_retained_owner();

        if(show_close_button == value)
        {
            return;
        }

        auto previous = show_close_button;
        show_close_button = value;
        get_runtime().cancel_title_interaction(*this);
        notify_property_changed(U"show_close_button", previous, show_close_button, &on_show_close_button_changed);
    }

    bool window::get_movable() const
    {
        return movable;
    }

    void window::set_movable(bool value)
    {
        auto retained = get_retained_owner();

        if(movable == value)
        {
            return;
        }

        auto previous = movable;
        movable = value;

        if(!value)
        {
            get_runtime().cancel_window_gesture(*this, interaction_target_t::move);
        }

        notify_property_changed(U"movable", previous, movable, &on_movable_changed);
    }

    bool window::get_rotatable() const
    {
        return rotatable;
    }

    void window::set_rotatable(bool value)
    {
        auto retained = get_retained_owner();

        if(rotatable == value)
        {
            return;
        }

        double previous_thickness = get_rotation_frame_thickness();
        validate_surface_size(get_surface_rectangle(get_rect(), (value || resizable) && !get_auxiliary(), get_show_title_bar(), get_menu_height()), physical_scale);
        rotatable = value;

        if(!value)
        {
            get_runtime().cancel_window_gesture(*this, interaction_target_t::rotate);
        }

        if(get_rotation_frame_thickness() != previous_thickness)
        {
            refresh_layout();
        }

        notify_property_changed(U"rotatable", true, &on_rotatable_changed);
    }

    bool window::get_resizable() const
    {
        return resizable;
    }

    void window::set_resizable(bool value)
    {
        auto retained = get_retained_owner();

        if(resizable == value)
        {
            return;
        }

        double previous_thickness = get_rotation_frame_thickness();
        validate_surface_size(get_surface_rectangle(get_rect(), (rotatable || value) && !get_auxiliary(), get_show_title_bar(), get_menu_height()), physical_scale);
        resizable = value;

        if(!value)
        {
            get_runtime().cancel_window_gesture(*this, interaction_target_t::resize);
        }

        if(get_rotation_frame_thickness() != previous_thickness)
        {
            refresh_layout();
        }

        notify_property_changed(U"resizable", true, &on_resizable_changed);
    }

    bool window::get_scalable() const
    {
        return scalable;
    }

    void window::set_scalable(bool value)
    {
        auto retained = get_retained_owner();

        if(scalable == value)
        {
            return;
        }

        scalable = value;

        if(!value)
        {
            get_runtime().cancel_window_gesture(*this, interaction_target_t::scale);
        }

        notify_property_changed(U"scalable", true, &on_scalable_changed);
    }

    bool window::get_curvature_adjustable() const
    {
        return curvature_adjustable;
    }

    void window::set_curvature_adjustable(bool value)
    {
        auto retained = get_retained_owner();

        if(curvature_adjustable == value)
        {
            return;
        }

        auto previous = curvature_adjustable;
        curvature_adjustable = value;

        if(!value)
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

        notify_property_changed(U"curvature_adjustable", previous, curvature_adjustable, &on_curvature_adjustable_changed);
    }

    double window::get_physical_width() const
    {
        return (static_cast<double>(get_surface_rectangle().width) / render_style::LOGICAL_PIXELS_PER_METER) * physical_scale;
    }

    double window::get_physical_height() const
    {
        return (static_cast<double>(get_surface_rectangle().height) / render_style::LOGICAL_PIXELS_PER_METER) * physical_scale;
    }

    render_rectangle_t window::get_corner_handle_rectangle(bool right) const
    {
        if(right ? !get_scalable() : !get_curvature_adjustable())
        {
            return {};
        }

        auto client = get_client_rectangle();
        double available_width = (get_scalable() && get_curvature_adjustable()) ? (client.width * 0.5) : client.width;
        double width = min(available_width, render_style::WINDOW_RESIZE_HIT_SIZE);
        double height = min(client.height, render_style::WINDOW_RESIZE_HIT_SIZE);
        return {right ? ((client.left + client.width) - width) : client.left, (client.top + client.height) - height, width, height};
    }

    bool window::is_corner_handle_at(bool right, double left, double top) const
    {
        auto rectangle = get_corner_handle_rectangle(right);
        return ((left >= rectangle.left) && (left < (rectangle.left + rectangle.width))) && ((top >= rectangle.top) && (top < (rectangle.top + rectangle.height)));
    }

    void window::render_corner_handle(render_context &context, bool right) const
    {
        auto rectangle = get_corner_handle_rectangle(right);

        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return;
        }

        double bottom = rectangle.top + rectangle.height;
        double edge = right ? (rectangle.left + rectangle.width) : rectangle.left;
        double direction = right ? -1.0 : 1.0;
        auto target = right ? interaction_target_t::scale : interaction_target_t::curvature_adjust;
        bool hovered = false;
        bool selected = false;

        for(const auto &[hand, pointer] : get_runtime().pointer_map)
        {
            selected = selected || (pointer.capture && ((pointer.capture->window == get_id()) && (pointer.capture->target == target)));
            hovered = hovered || (pointer.hover && (((pointer.hover->window == get_id()) && (pointer.hover->target == target)) && !pointer.hover->blocked));
        }

        if(selected || hovered)
        {
            context.fill(rectangle, selected ? render_style::SELECTED_ITEM_BACKGROUND_COLOR : render_style::HOVERED_ITEM_BACKGROUND_COLOR);
        }

        uint32_t foreground = selected ? render_style::FOCUSED_OUTLINE_COLOR : (hovered ? render_style::HOVERED_OUTLINE_COLOR : get_title_foreground_color());
        double scale = min(rectangle.width, rectangle.height) / render_style::WINDOW_RESIZE_HIT_SIZE;
        double thickness = ((hovered && !selected) ? render_style::WINDOW_CLOSE_ICON_THICKNESS : render_style::FOCUSED_OUTLINE_THICKNESS) * scale;
        double outer = render_style::WINDOW_RESIZE_OUTER_OFFSET * scale;
        double long_inner = render_style::WINDOW_RESIZE_LONG_INNER_OFFSET * scale;
        double short_inner = render_style::WINDOW_RESIZE_SHORT_INNER_OFFSET * scale;
        context.draw_line(edge + (direction * long_inner), bottom - outer, edge + (direction * outer), bottom - long_inner, foreground, thickness);
        context.draw_line(edge + (direction * short_inner), bottom - outer, edge + (direction * outer), bottom - short_inner, foreground, thickness);
    }

    void window::render_window_frame(render_context &context, bool spatial_handle) const
    {
        auto surface = get_surface_rectangle();
        double width = static_cast<double>(surface.width);
        double height = static_cast<double>(surface.height);
        auto body = get_body_rectangle();
        double body_right = body.left + body.width;
        double body_bottom = body.top + body.height;
        auto client = get_client_rectangle();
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

        context.push_clip(client);
        context.render_control_list(*this);
        context.render_overlay_list(*this);
        context.pop_clip();
        render_corner_handle(context, true);
        render_corner_handle(context, false);

        if(get_show_border())
        {
            context.outline(context.get_inset_rectangle(body, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET, render_style::WINDOW_OUTLINE_INSET), render_style::WINDOW_OUTLINE_COLOR, render_style::WINDOW_OUTLINE_THICKNESS);
        }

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

    window::~window()
    {
        if(!get_has_runtime())
        {
            return;
        }

        try
        {
            get_runtime().close(get_runtime().get_window_by_id(get_id()), dialog_result_t::cancel, U"destroy", true);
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
        }
    }

    void window::show()
    {
        auto retained = get_retained_owner();
        get_runtime().show(*this);
    }

    void window::hide()
    {
        auto retained = get_retained_owner();
        get_runtime().hide(*this);
    }

    void window::show_hidden()
    {
        auto retained = get_retained_owner();
        get_runtime().show(*this, false);
    }

    bool window::close(bool force)
    {
        auto retained = get_retained_owner();
        get_runtime().close(get_runtime().get_window_by_id(get_id()), dialog_result_t::none, U"program", force);
        return closed;
    }

    void window::activate()
    {
        auto retained = get_retained_owner();
        get_runtime().activate(get_id());
    }

    dialog_result_t window::show_dialog(window &owner_window)
    {
        auto retained = get_retained_owner();
        return get_runtime().show_dialog(*this, &owner_window);
    }

    bool window::get_loaded() const
    {
        return loaded;
    }

    bool window::get_closed() const
    {
        return closed;
    }

    dialog_result_t window::get_dialog_result() const
    {
        return dialog_result;
    }

    void window::set_dialog_result(dialog_result_t value)
    {
        auto retained = get_retained_owner();
        REQUIRE(value <= dialog_result_t::no, error_key_t::property_type_mismatch, "dialog_result");
        auto previous = dialog_result;
        dialog_result = value;

        if((dialog && !closing) && (value != dialog_result_t::none))
        {
            try
            {
                if(!close())
                {
                    dialog_result = previous;
                }
            }
            catch(...)
            {
                if(dialog)
                {
                    dialog_result = previous;
                }

                throw;
            }
        }
    }

    void window::set_rect(const rectangle_t &value)
    {
        auto retained = get_retained_owner();
        validate_surface_size(get_surface_rectangle(value, get_rotation_frame_thickness() > 0.0, get_show_title_bar(), get_menu_height()), physical_scale);
        container_control::set_rect(value);
    }

    void window::set_size(uint64_t width, uint64_t height)
    {
        auto retained = get_retained_owner();
        auto rectangle = get_rect();
        rectangle.width = width;
        rectangle.height = height;
        set_rect(rectangle);
    }

    void window::reparent(reference_object_t reference, bool keep_world)
    {
        auto retained = get_retained_owner();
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
        auto retained = get_retained_owner();

        if(internal == value)
        {
            return;
        }

        validate_surface_size(get_surface_rectangle(get_rect(), (rotatable || resizable) && !value, get_show_title_bar(), get_menu_height()), physical_scale);
        auto previous = internal;
        internal = value;
        get_runtime().clear_reference_pose(*this);

        if(value)
        {
            get_runtime().cancel_title_interaction(*this);
        }

        notify_property_changed(U"auxiliary", previous, internal);
    }

    bool window::center_at_view(double distance)
    {
        REQUIRE(isfinite(distance) && (distance > 0.0), error_key_t::position_invalid);
        auto retained = get_retained_owner();
        auto &runtime = get_runtime();
        auto head = runtime.frame_map.find(get_reference_object_name(reference_object_t::head));
        auto reference = runtime.get_reference(*this);

        if(((head == runtime.frame_map.end()) || !head->second) || !reference)
        {
            return false;
        }

        pose_t offset{vec3_t{-get_physical_width() * 0.5, get_physical_height() * 0.5, -distance}, quat_t{}};
        auto local = reference->get_inverse() * ((*head->second) * offset);
        set_position(local.position);
        set_rotation(local.rotation.get_euler_angle_vector());
        return true;
    }

    render_rectangle_t window::get_menu_area_rectangle() const
    {
        return get_menu_rectangle();
    }
}