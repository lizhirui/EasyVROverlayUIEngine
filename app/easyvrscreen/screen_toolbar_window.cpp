#include "screen_toolbar_window.h"
#include "screen_configuration.h"
#include "screen_toolbar_checkbox.h"
#include "screen_toolbar_panel.h"
#include "screen_window.h"
#include <algorithm>
#include <cmath>
#include <format>

using namespace easyvrui;
using namespace std;

u32string screen_toolbar_window::format_number(uint64_t value)
{
    auto text = to_string(value);
    return {text.begin(), text.end()};
}

u32string screen_toolbar_window::format_rate(double value)
{
    if(!isfinite(value) || (value < 0.0))
    {
        return U"—";
    }

    auto text = format("{:.1f}", value);
    return {text.begin(), text.end()};
}

class screen_toolbar_window::hover_target : public control
{
    protected:
        void render(render_context &) const override
        {
        }

    public:
        explicit hover_target(const u32string &name) : control(name)
        {
        }
};

screen_toolbar_window::screen_toolbar_window(const u32string &name, const screen_input_setting_t &input_setting) : screen_toolbar_ui(name)
{
    replace_panel();
    pin_button = replace_icon_button(button_pin, screen_toolbar_icon_t::pin);
    power_button = replace_icon_button(button_exit, screen_toolbar_icon_t::power);

    for(auto *entry : {&checkbox_pointer, &checkbox_keyboard, &checkbox_virtual_keyboard, &checkbox_ime})
    {
        replace_checkbox(*entry);
    }

    base_panel_rectangle = panel_toolbar->get_rect();
    base_window_rectangle = get_rect();
    set_panel_visible(false);
    bind_hover(*this);
    bind_hover(*panel_toolbar);

    for(auto *item : panel_toolbar->get_control_list().get_item_list())
    {
        auto *caption = static_cast<text_control *>(item);
        geometry_list.push_back({caption, item->get_rect(), caption->get_font()});
        bind_hover(*item);
    }

    checkbox_pointer->set_checked(input_setting.accept_pointer);
    checkbox_keyboard->set_checked(input_setting.accept_keyboard);
    checkbox_virtual_keyboard->set_checked(input_setting.enable_virtual_keyboard);
    checkbox_ime->set_checked(input_setting.enable_ime);
    virtual_keyboard_hover = make_shared<hover_target>(U"hover_virtual_keyboard");
    ime_hover = make_shared<hover_target>(U"hover_ime");

    for(const auto &item : {virtual_keyboard_hover, ime_hover})
    {
        bind_hover(*item);
    }

    refresh_keyboard_input();

    for(const auto &entry : {checkbox_pointer, checkbox_keyboard, checkbox_virtual_keyboard, checkbox_ime})
    {
        entry->on_checked_changed.add([this](control_base &, const event_args_t &)
        {
            notify_input_changed();
        });
    }

    button_pin->on_click.add([this](control_base &, const event_args_t &)
    {
        set_pinned(!pinned);

        if(save_pin)
        {
            save_pin(pinned);
        }
    });

    button_reset_default->on_click.add([this](control_base &, const event_args_t &)
    {
        if(auto item = target.lock(); item && reset_target)
        {
            reset_target(*item);
        }
    });

    button_exit->on_click.add([this](control_base &, const event_args_t &)
    {
        if(request_exit)
        {
            request_exit();
        }
    });
}

void screen_toolbar_window::replace_panel()
{
    auto background = make_shared<screen_toolbar_panel>(panel_toolbar->get_name());
    background->set_rect(panel_toolbar->get_rect());
    background->set_background_color(TOOLBAR_BACKGROUND_COLOR);
    auto &template_list = panel_toolbar->get_control_list();

    while(!template_list.is_empty())
    {
        background->get_control_list().add(template_list.remove(0u));
    }

    get_control_list().remove(*panel_toolbar);
    panel_toolbar = background;
    get_control_list().add(panel_toolbar);
}

void screen_toolbar_window::replace_control(control &entry, const shared_ptr<control> &item)
{
    item->set_rect(entry.get_rect());
    item->set_tab_index(entry.get_tab_index());
    item->set_enabled(entry.get_enabled());
    item->set_visible(entry.get_visible());
    auto &child_list = panel_toolbar->get_control_list();
    size_t index = child_list.get_index(entry);
    child_list.remove(index);
    child_list.insert(index, item);
}

void screen_toolbar_window::replace_checkbox(shared_ptr<checkbox> &entry)
{
    auto item = make_shared<screen_toolbar_checkbox>(entry->get_name());
    item->set_font(entry->get_font());
    item->set_foreground_color(entry->get_foreground_color());
    item->set_background_color(entry->get_background_color());
    item->set_text(entry->get_text());
    item->set_checked(entry->get_checked());
    replace_control(*entry, item);
    entry = item;
}

shared_ptr<screen_toolbar_icon_button> screen_toolbar_window::replace_icon_button(shared_ptr<button> &entry, screen_toolbar_icon_t symbol)
{
    auto item = make_shared<screen_toolbar_icon_button>(entry->get_name(), symbol);
    item->set_font(entry->get_font());
    item->set_hint_text(entry->get_tooltip_text());
    replace_control(*entry, item);
    entry = item;
    return item;
}

void screen_toolbar_window::set_panel_visible(bool value)
{
    panel_toolbar->set_visible(value);
}

void screen_toolbar_window::bind_hover(control &item)
{
    auto enter = [this](control_base &, const pointer_event_args_t &event)
    {
        hover_hand_set.insert(event.hand);
        hide_after.reset();
        set_panel_visible(true);
    };

    item.on_pointer_enter.add(enter);
    item.on_pointer_move.add(enter);

    item.on_pointer_leave.add([this](control_base &, const pointer_event_args_t &event)
    {
        hover_hand_set.erase(event.hand);

        if(!pinned && hover_hand_set.empty())
        {
            hide_after = chrono::steady_clock::now() + HIDE_DELAY;
        }
    });
}

void screen_toolbar_window::notify_input_changed()
{
    refresh_keyboard_input();

    if(save_input)
    {
        save_input({checkbox_pointer->get_checked(), checkbox_keyboard->get_checked(), checkbox_virtual_keyboard->get_checked(), checkbox_ime->get_checked()});
    }
}

void screen_toolbar_window::refresh_keyboard_input()
{
    bool keyboard_enabled = checkbox_keyboard->get_checked();
    checkbox_virtual_keyboard->set_enabled(keyboard_enabled);
    checkbox_ime->set_enabled(keyboard_enabled);
    auto &panel_control_list = panel_toolbar->get_control_list();

    for(const auto &item : {virtual_keyboard_hover, ime_hover})
    {
        if(keyboard_enabled && item->get_parent())
        {
            panel_control_list.remove(*item);
        }
        else if(!keyboard_enabled && !item->get_parent())
        {
            panel_control_list.add(item);
        }
    }
}

void screen_toolbar_window::set_rate_caption(const u32string &capture, const u32string &render)
{
    capture_caption = capture;
    render_caption = render;
}

void screen_toolbar_window::set_pin_caption(const u32string &pin, const u32string &unpin)
{
    pin_caption = pin;
    unpin_caption = unpin;
    set_pinned(pinned);
}

void screen_toolbar_window::set_exit_caption(const u32string &caption)
{
    power_button->set_hint_text(caption);
}

void screen_toolbar_window::set_pinned(bool value)
{
    pinned = value;
    const auto &caption = pinned ? unpin_caption : pin_caption;
    pin_button->set_hint_text(caption);
    pin_button->set_pinned(value);

    if(pinned)
    {
        hide_after.reset();
        set_panel_visible(!target.expired());
    }
    else if(panel_toolbar->get_visible() && hover_hand_set.empty())
    {
        hide_after = chrono::steady_clock::now() + HIDE_DELAY;
    }
}

void screen_toolbar_window::set_target(const shared_ptr<screen_window> &item)
{
    if(target.lock() == item)
    {
        return;
    }

    target = item;
    hover_hand_set.clear();
    hide_after.reset();
    set_panel_visible(pinned && static_cast<bool>(item));
    refresh_target();
}

double screen_toolbar_window::get_density_scale() const
{
    return density_scale;
}

double screen_toolbar_window::get_density_limit() const
{
    // The compact localized rows can approach a 4K texture at slightly over 4×.
    static constexpr double MAXIMUM_DENSITY_SCALE = 4.5;
    // Width, padding and uniform gaps are rounded independently before painting.
    uint64_t rounding_margin = static_cast<uint64_t>(geometry_list.size()) + 1u;
    double texture_limit = static_cast<double>(MAXIMUM_TEXTURE_WIDTH - rounding_margin) / static_cast<double>(base_window_rectangle.width);
    return min(MAXIMUM_DENSITY_SCALE, texture_limit);
}

void screen_toolbar_window::update_density(double physical_width, uint64_t surface_width)
{
    static constexpr double MINIMUM_PIXEL_PER_METER = 2200.0;
    static constexpr double MINIMUM_DENSITY_SCALE = 1.5;
    static constexpr double DENSITY_STEP = 0.125;
    static constexpr double DENSITY_CHANGE_THRESHOLD = 0.15;
    double pixel_width = max(MINIMUM_PIXEL_PER_METER * physical_width, static_cast<double>(surface_width));
    double requested = pixel_width / static_cast<double>(base_window_rectangle.width);
    double quantized = ceil(requested / DENSITY_STEP) * DENSITY_STEP;
    double limit = get_density_limit();
    double next = min(limit, max(MINIMUM_DENSITY_SCALE, quantized));

    if((abs(next - density_scale) >= DENSITY_CHANGE_THRESHOLD) || (density_scale > limit))
    {
        density_scale = next;
        apply_layout();
    }
}

uint64_t screen_toolbar_window::scale_pixel(uint64_t value) const
{
    return static_cast<uint64_t>(round(static_cast<double>(value) * density_scale));
}

double screen_toolbar_window::get_caption_width(const control_geometry_t &entry, const font_t &face) const
{
    if(entry.item == label_frame_rate.get())
    {
        return max(measure_text(capture_caption + U" 8888.8", face), measure_text(render_caption + U" 8888.8", face));
    }

    if(auto caption = dynamic_cast<label *>(entry.item))
    {
        return measure_text(caption->get_text(), face);
    }

    if(auto option = dynamic_cast<screen_toolbar_checkbox *>(entry.item))
    {
        return measure_text(option->get_text(), face);
    }

    return measure_text(button_reset_default->get_text(), face);
}

double screen_toolbar_window::get_text_chrome(const control_geometry_t &entry)
{
    if(dynamic_cast<screen_toolbar_checkbox *>(entry.item))
    {
        return screen_toolbar_checkbox::get_horizontal_chrome();
    }

    return render_style::TEXT_HORIZONTAL_PADDING * 2.0;
}

void screen_toolbar_window::apply_layout()
{
    uint64_t edge_padding = scale_pixel(BASE_EDGE_PADDING);
    uint64_t gap = scale_pixel(BASE_CONTROL_GAP);
    uint64_t left = edge_padding;

    for(const auto &entry : geometry_list)
    {
        auto rectangle = entry.rectangle;
        rectangle.left = left;
        rectangle.top = scale_pixel(rectangle.top);
        rectangle.width = scale_pixel(rectangle.width);
        rectangle.height = scale_pixel(rectangle.height);
        auto face = entry.font;
        face.size = scale_pixel(face.size);

        if((entry.item != pin_button.get()) && (entry.item != power_button.get()))
        {
            // Whole-pixel font sizes can round up even when the available width rounds down.
            double caption_width = static_cast<double>(rectangle.width) - (get_text_chrome(entry) * density_scale);

            while((face.size > 1u) && (get_caption_width(entry, face) > caption_width))
            {
                face.size--;
            }
        }

        entry.item->set_font(face);
        entry.item->set_rect(rectangle);
        left += rectangle.width + gap;

        if(auto item = dynamic_cast<screen_toolbar_checkbox *>(entry.item))
        {
            item->set_density_scale(density_scale);
        }
    }

    pin_button->set_density_scale(density_scale);
    power_button->set_density_scale(density_scale);
    virtual_keyboard_hover->set_rect(checkbox_virtual_keyboard->get_rect());
    ime_hover->set_rect(checkbox_ime->get_rect());
    uint64_t width = (left - gap) + edge_padding;
    uint64_t height = scale_pixel(base_window_rectangle.height);

    if((get_rect().width != width) || (get_rect().height != height))
    {
        set_curvature(0.0);
        set_size(width, height);
    }

    uint64_t panel_top = scale_pixel(base_panel_rectangle.top);
    panel_toolbar->set_rect({0u, panel_top, width, height - panel_top});
}

void screen_toolbar_window::refresh_layout()
{
    static constexpr double TEXT_CLIP_MARGIN = 1.0;
    uint64_t width = BASE_EDGE_PADDING;

    for(auto &entry : geometry_list)
    {
        if((entry.item != pin_button.get()) && (entry.item != power_button.get()))
        {
            entry.rectangle.width = static_cast<uint64_t>(ceil((get_caption_width(entry, entry.font) + get_text_chrome(entry)) + TEXT_CLIP_MARGIN));
        }

        width += entry.rectangle.width + BASE_CONTROL_GAP;
    }

    base_window_rectangle.width = (width - BASE_CONTROL_GAP) + BASE_EDGE_PADDING;
    density_scale = min(density_scale, get_density_limit());
    apply_layout();
}

void screen_toolbar_window::refresh_target()
{
    if(auto item = target.lock())
    {
        auto size = format_number(item->get_display_width()) + (U"×" + format_number(item->get_display_height()));
        label_monitor->set_text(U"#" + (format_number(item->get_screen_control().get_screen_id() + 1u) + (U"  " + size)));
        refresh_rate();
        refresh_layout();
    }
}

void screen_toolbar_window::refresh_rate()
{
    if(auto item = target.lock())
    {
        const auto &control = item->get_screen_control();
        auto capture = capture_caption + (U" " + format_rate(control.get_capture_frame_rate()));
        auto render = render_caption + (U" " + format_rate(control.get_render_frame_rate()));
        label_frame_rate->set_text(capture + (U"\n" + render));
    }
}

void screen_toolbar_window::update_hover(chrono::steady_clock::time_point now)
{
    if((!pinned && hide_after) && (now >= *hide_after))
    {
        hide_after.reset();
        set_panel_visible(false);
    }
}