#include "virtual_keyboard.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/window.h"
#include "easyvr/render/render_style.h"
#include "easyvr/core/ui_runtime.h"
#include "driver/process/application_environment.h"
#include <algorithm>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <unordered_map>

using namespace std;
using namespace easyvr;

class virtual_keyboard::implementation
{
    public:
        struct keyboard_key_t
        {
            u32string command;
            u32string lower;
            u32string upper;
            u32string language_key;
            u32string alternate;
            u32string raw_key;
            shared_ptr<button> control;
        };

        unordered_map<uint64_t, keyboard_key_t> key_map;
        u32string system_language;
};

virtual_keyboard::virtual_keyboard() : state(make_shared<implementation>())
{
    try
    {
        build_keyboard();
        refresh_language();
    }
    catch(...)
    {
        close_keyboard();
        throw;
    }
}

virtual_keyboard::~virtual_keyboard()
{
    close_keyboard();
}

void virtual_keyboard::close_keyboard() noexcept
{
    if(!panel)
    {
        return;
    }

    panel->on_hidden.clear();
    panel->on_closing.clear();

    for(const auto &[id, key] : state->key_map)
    {
        key.control->on_click.clear();
    }

    try
    {
        release_modifier_state();
    }
    catch(...)
    {
    }

    try
    {
        panel->hide();
    }
    catch(...)
    {
    }

    try
    {
        panel->close("cancel", true);
    }
    catch(...)
    {
    }
}

font_t virtual_keyboard::get_keyboard_font() const
{
    font_t result;
    result.family = translation_table.get_text(U"keyboard_font");
    result.size = uniform_font_size;
    return result;
}

void virtual_keyboard::add_key(const char *name, const char *language_key, const char *lower, const char *upper, const char *command, const char *alternate, uint64_t left, uint64_t top, uint64_t width, uint64_t height)
{
    u32string key_name = convert_str_to_u32str(name);
    u32string key_language = convert_str_to_u32str(language_key);
    u32string key_lower = convert_str_to_u32str(lower);
    u32string key_upper = convert_str_to_u32str(upper);
    u32string key_command = convert_str_to_u32str(command);
    u32string key_alternate = convert_str_to_u32str(alternate);
    u32string raw_key = key_name.starts_with(U"key_numpad_") ? key_name.substr(4u) : key_lower;
    auto key = make_shared<button>(key_name);
    u32string caption = key_language.empty() ? key_lower : translation_table.get_text(key_language);
    key->set_rect(rectangle_t{left, top, width, height});
    key->set_text(caption);
    key->set_font(get_keyboard_font());

    key->on_click += [this](control_base &source, event_data_t &)
    {
        activate_key(source.get_id());
    };

    state->key_map.emplace(key->get_id(), implementation::keyboard_key_t{key_command, key_lower, key_upper, key_language, key_alternate, raw_key, key});
    panel->get_control_list().add(key);
}

void virtual_keyboard::add_text(const char *name, const char *lower, const char *upper, uint64_t left, uint64_t top, uint64_t width, uint64_t height)
{
    add_key(name, "", lower, upper, "text", "", left, top, width, height);
}

void virtual_keyboard::add_command(const char *name, const char *caption, const char *command, uint64_t left, uint64_t top, uint64_t width, uint64_t height, const char *language_key)
{
    add_key(name, language_key, caption, "", command, "", left, top, width, height);
}

void virtual_keyboard::add_numpad(const char *name, const char *caption, const char *text, const char *alternate, uint64_t left, uint64_t top, uint64_t width, uint64_t height)
{
    add_key(name, "", caption, text, "numpad", alternate, left, top, width, height);
}

void virtual_keyboard::build_keyboard()
{
    panel = make_shared<window>(VIRTUAL_KEYBOARD_NAME);
    panel->set_tracking_mode_set({});
    panel->set_reference_object(reference_object_t{reference_object_type_t::input_ui, 0u});
    panel->set_position(vec3_t{});
    panel->set_auxiliary(true);
    panel->set_title(translation_table.get_text(U"keyboard_title"));
    panel->set_rect(rectangle_t{0u, 0u, PANEL_LOGICAL_WIDTH, PANEL_LOGICAL_HEIGHT});
    panel->set_physical_scale(PANEL_PHYSICAL_SCALE);
    panel->set_show_close_button(false);
    panel->set_resizable(false);
    panel->set_curvature_adjustable(false);
    panel->set_movable(false);

    panel->on_hidden += [this](control_base &, event_data_t &)
    {
        if((get_state().active) && !physical)
        {
            dismissed = true;
        }

        release_modifier_state();
    };

    panel->on_closing += [this](control_base &, event_data_t &event)
    {
        event.data.remove(U"cancel");
        event.data.insert(U"cancel", true);
        hide_keyboard();
    };

    add_command("key_escape", "Esc", "Escape", 12, 56, 52, 38);
    add_command("key_f1", "F1", "F1", 92, 56, 52, 38);
    add_command("key_f2", "F2", "F2", 148, 56, 52, 38);
    add_command("key_f3", "F3", "F3", 204, 56, 52, 38);
    add_command("key_f4", "F4", "F4", 260, 56, 52, 38);
    add_command("key_f5", "F5", "F5", 336, 56, 52, 38);
    add_command("key_f6", "F6", "F6", 392, 56, 52, 38);
    add_command("key_f7", "F7", "F7", 448, 56, 52, 38);
    add_command("key_f8", "F8", "F8", 504, 56, 52, 38);
    add_command("key_f9", "F9", "F9", 580, 56, 52, 38);
    add_command("key_f10", "F10", "F10", 636, 56, 52, 38);
    add_command("key_f11", "F11", "F11", 692, 56, 52, 38);
    add_command("key_f12", "F12", "F12", 748, 56, 52, 38);
    add_command("key_print_screen", "PrtSc", "PrintScreen", 880, 56, 60, 38);
    add_command("key_scroll_lock", "ScrLk", "ScrollLock", 944, 56, 60, 38);
    add_command("key_pause", "Pause", "Pause", 1008, 56, 60, 38);
    add_command("key_cut", "", "cut", 1080, 56, 84, 38, "keyboard_cut");
    add_command("key_copy", "", "copy", 1170, 56, 84, 38, "keyboard_copy");
    add_command("key_paste", "", "paste", 1260, 56, 88, 38, "keyboard_paste");
    add_text("key_grave", "`", "~", 12, 108);
    add_text("key_1", "1", "!", 68, 108);
    add_text("key_2", "2", "@", 124, 108);
    add_text("key_3", "3", "#", 180, 108);
    add_text("key_4", "4", "$", 236, 108);
    add_text("key_5", "5", "%", 292, 108);
    add_text("key_6", "6", "^", 348, 108);
    add_text("key_7", "7", "&", 404, 108);
    add_text("key_8", "8", "*", 460, 108);
    add_text("key_9", "9", "(", 516, 108);
    add_text("key_0", "0", ")", 572, 108);
    add_text("key_minus", "-", "_", 628, 108);
    add_text("key_equals", "=", "+", 684, 108);
    add_command("key_backspace", "Backspace", "Backspace", 740, 108, 116);
    add_command("key_tab", "Tab", "Tab", 12, 160, 80);
    add_text("key_q", "q", "Q", 96, 160);
    add_text("key_w", "w", "W", 152, 160);
    add_text("key_e", "e", "E", 208, 160);
    add_text("key_r", "r", "R", 264, 160);
    add_text("key_t", "t", "T", 320, 160);
    add_text("key_y", "y", "Y", 376, 160);
    add_text("key_u", "u", "U", 432, 160);
    add_text("key_i", "i", "I", 488, 160);
    add_text("key_o", "o", "O", 544, 160);
    add_text("key_p", "p", "P", 600, 160);
    add_text("key_left_bracket", "[", "{", 656, 160);
    add_text("key_right_bracket", "]", "}", 712, 160);
    add_text("key_backslash", "\\", "|", 768, 160, 88);
    add_command("key_caps", "Caps", "CapsLock", 12, 212, 94);
    add_text("key_a", "a", "A", 110, 212);
    add_text("key_s", "s", "S", 166, 212);
    add_text("key_d", "d", "D", 222, 212);
    add_text("key_f", "f", "F", 278, 212);
    add_text("key_g", "g", "G", 334, 212);
    add_text("key_h", "h", "H", 390, 212);
    add_text("key_j", "j", "J", 446, 212);
    add_text("key_k", "k", "K", 502, 212);
    add_text("key_l", "l", "L", 558, 212);
    add_text("key_semicolon", ";", ":", 614, 212);
    add_text("key_quote", "'", "\"", 670, 212);
    add_command("key_enter", "Enter", "Enter", 726, 212, 130);
    add_command("key_left_shift", "Shift", "Shift", 12, 264, 122);
    add_text("key_z", "z", "Z", 138, 264);
    add_text("key_x", "x", "X", 194, 264);
    add_text("key_c", "c", "C", 250, 264);
    add_text("key_v", "v", "V", 306, 264);
    add_text("key_b", "b", "B", 362, 264);
    add_text("key_n", "n", "N", 418, 264);
    add_text("key_m", "m", "M", 474, 264);
    add_text("key_comma", ",", "<", 530, 264);
    add_text("key_period", ".", ">", 586, 264);
    add_text("key_slash", "/", "?", 642, 264);
    add_command("key_right_shift", "Shift", "Shift", 698, 264, 158);
    add_command("key_left_ctrl", "Ctrl", "Ctrl", 12, 316, 70);
    add_command("key_left_win", "Win", "Meta", 86, 316, 66);
    add_command("key_left_alt", "Alt", "Alt", 156, 316, 66);
    add_command("key_space", "Space", "Space", 226, 316, 350);
    add_command("key_right_alt", "Alt", "Alt", 580, 316, 66);
    add_command("key_right_win", "Win", "Meta", 650, 316, 66);
    add_command("key_menu", "Menu", "Menu", 720, 316, 66);
    add_command("key_right_ctrl", "Ctrl", "Ctrl", 790, 316, 66);
    add_command("key_insert", "Ins", "Insert", 880, 108, 60);
    add_command("key_home", "Home", "Home", 944, 108, 60);
    add_command("key_page_up", "PgUp", "PageUp", 1008, 108, 60);
    add_command("key_delete", "Del", "Delete", 880, 160, 60);
    add_command("key_end", "End", "End", 944, 160, 60);
    add_command("key_page_down", "PgDn", "PageDown", 1008, 160, 60);
    add_command("key_up", "Up", "Up", 944, 264, 60);
    add_command("key_left", "Left", "Left", 880, 316, 60);
    add_command("key_down", "Down", "Down", 944, 316, 60);
    add_command("key_right", "Right", "Right", 1008, 316, 60);
    add_command("key_num_lock", "Num", "NumLock", 1080, 108, 64);
    add_text("key_numpad_divide", "/", "/", 1148, 108, 64);
    add_text("key_numpad_multiply", "*", "*", 1216, 108, 64);
    add_text("key_numpad_subtract", "-", "-", 1284, 108, 64);
    add_numpad("key_numpad_7", "7", "7", "Home", 1080, 160);
    add_numpad("key_numpad_8", "8", "8", "Up", 1148, 160);
    add_numpad("key_numpad_9", "9", "9", "PageUp", 1216, 160);
    add_text("key_numpad_add", "+", "+", 1284, 160, 64, 96);
    add_numpad("key_numpad_4", "4", "4", "Left", 1080, 212);
    add_numpad("key_numpad_5", "5", "5", "Clear", 1148, 212);
    add_numpad("key_numpad_6", "6", "6", "Right", 1216, 212);
    add_numpad("key_numpad_1", "1", "1", "End", 1080, 264);
    add_numpad("key_numpad_2", "2", "2", "Down", 1148, 264);
    add_numpad("key_numpad_3", "3", "3", "PageDown", 1216, 264);
    add_command("key_numpad_enter", "Enter", "Enter", 1284, 264, 64, 96);
    add_numpad("key_numpad_0", "0", "0", "Insert", 1080, 316, 132);
    add_numpad("key_numpad_decimal", ".", ".", "Delete", 1216, 316);
}

void virtual_keyboard::refresh_keyboard()
{
    auto &runtime = ui_runtime::get_current();
    uniform_font_size = KEY_FONT_SIZE;

    for(const auto &entry : state->key_map)
    {
        const auto &key = entry.second;
        const auto &item = key.control;
        auto caption = key.language_key.empty() ? key.lower : translation_table.get_text(key.language_key);

        while(uniform_font_size > 1u)
        {
            auto face = get_keyboard_font();
            double label_width = runtime.measure(caption, face);

            if(key.command == U"text")
            {
                label_width = max(label_width, runtime.measure(key.upper, face));
            }

            double available_width = max(1.0, static_cast<double>(item->get_rect().width) - (render_style::BUTTON_HORIZONTAL_PADDING * 2.0));

            if(label_width <= available_width)
            {
                break;
            }

            uniform_font_size--;
        }
    }

    auto face = get_keyboard_font();
    panel->set_title_font(face);

    for(const auto &entry : state->key_map)
    {
        const auto &key = entry.second;
        const auto &item = key.control;
        u32string caption = key.language_key.empty() ? key.lower : translation_table.get_text(key.language_key);

        if(key.command == U"text")
        {
            bool letter = (key.lower.size() == 1u) && ((key.lower[0u] >= U'a') && (key.lower[0u] <= U'z'));
            caption = letter ? ((capital_lock != shift) ? key.upper : key.lower) : (shift ? key.upper : key.lower);
        }

        bool selected = ((((((key.command == U"Shift") && shift) || ((key.command == U"CapsLock") && capital_lock)) || ((key.command == U"Ctrl") && ctrl)) || ((key.command == U"Alt") && alt)) || ((key.command == U"Meta") && meta)) || ((key.command == U"NumLock") && num_lock);
        uint32_t background = selected ? render_style::SELECTED_ITEM_BACKGROUND_COLOR : KEY_BACKGROUND_COLOR;
        bool changed = ((item->get_text() != caption) || (item->get_font() != face)) || (item->get_background_color() != background);

        if(changed)
        {
            item->set_text(caption);
            item->set_font(face);
            item->set_background_color(background);
        }
    }
}

void virtual_keyboard::refresh_language()
{
    auto language = convert_str_to_u32str(get_preferred_ui_language());

    if(state->system_language == language)
    {
        return;
    }

    translation_table.select_language(language);
    state->system_language = language;
    panel->set_title(translation_table.get_text(U"keyboard_title"));
    refresh_keyboard();
}

void virtual_keyboard::hide_keyboard()
{
    dismissed = true;
    exception_ptr error;

    try
    {
        release_modifier_state();
    }
    catch(...)
    {
        error = current_exception();
    }

    try
    {
        panel->hide();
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

void virtual_keyboard::release_modifier_state(bool send_release)
{
    bool changed = ((shift || ctrl) || alt) || meta;
    bool release_shift = shift;
    bool release_ctrl = ctrl;
    bool release_alt = alt;
    bool release_meta = meta;
    shift = false;
    ctrl = false;
    alt = false;
    meta = false;
    exception_ptr error;

    if(changed)
    {
        try
        {
            refresh_keyboard();
        }
        catch(...)
        {
            error = current_exception();
        }
    }

    if(!send_release)
    {
        if(error)
        {
            rethrow_exception(error);
        }

        return;
    }

    try
    {
        if(release_shift)
        {
            send_modifier_event(U"Shift", false);
        }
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
        if(release_ctrl)
        {
            send_modifier_event(U"Ctrl", false);
        }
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
        if(release_alt)
        {
            send_modifier_event(U"Alt", false);
        }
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
        if(release_meta)
        {
            send_modifier_event(U"Meta", false);
        }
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

void virtual_keyboard::activate_key(uint64_t control)
{
    auto found = state->key_map.find(control);

    if((((((found == state->key_map.end()) || physical) || !get_state().active) || get_draining()) || (dismissed)) || !panel->get_visible())
    {
        return;
    }

    const auto &key = found->second;

    if(key.command == U"Shift")
    {
        shift = !shift;
        send_modifier_event(U"Shift", shift);
        refresh_keyboard();
        return;
    }

    if(key.command == U"CapsLock")
    {
        if(((!shift && !ctrl) && !alt) && !meta)
        {
            capital_lock = !capital_lock;
        }

        send_key(U"CapsLock", shift, ctrl, U"", alt, meta);
        refresh_keyboard();
        return;
    }

    if(key.command == U"Ctrl")
    {
        ctrl = !ctrl;
        send_modifier_event(U"Ctrl", ctrl);
        refresh_keyboard();
        return;
    }

    if(key.command == U"Alt")
    {
        alt = !alt;
        send_modifier_event(U"Alt", alt);
        refresh_keyboard();
        return;
    }

    if(key.command == U"Meta")
    {
        meta = !meta;
        send_modifier_event(U"Meta", meta);
        refresh_keyboard();
        return;
    }

    if(key.command == U"NumLock")
    {
        num_lock = !num_lock;
        send_key(U"NumLock", shift, ctrl, U"", alt, meta);
        refresh_keyboard();
        return;
    }

    if(((key.command == U"copy") || (key.command == U"paste")) || (key.command == U"cut"))
    {
        send_key((key.command == U"copy") ? U"c" : ((key.command == U"paste") ? U"v" : U"x"), false, true);
        release_modifier_state();
        return;
    }

    if(key.command == U"text")
    {
        u32string text = shift ? key.upper : key.lower;

        if((key.lower.size() == 1u) && ((key.lower[0u] >= U'a') && (key.lower[0u] <= U'z')))
        {
            text = (capital_lock != shift) ? key.upper : key.lower;
        }

        send_key(key.raw_key, shift, ctrl, text, alt, meta);
    }
    else if(key.command == U"Space")
    {
        send_key(U"Space", shift, ctrl, U" ", alt, meta);
    }
    else if(key.command == U"numpad")
    {
        if(num_lock != shift)
        {
            send_key(key.raw_key, shift, ctrl, key.upper, alt, meta);
        }
        else if(!key.alternate.empty())
        {
            send_key(key.alternate, shift, ctrl, U"", alt, meta);
        }
    }
    else
    {
        send_key(key.command, shift, ctrl, U"", alt, meta);
    }

    release_modifier_state();
}

void virtual_keyboard::process_state(input_ui_state_t &input_state)
{
    bool was_active = active;
    active = input_state.active;
    physical = input_state.physical;
    refresh_language();

    if(!active)
    {
        exception_ptr error;

        try
        {
            release_modifier_state(false);
        }
        catch(...)
        {
            error = current_exception();
        }

        dismissed = false;

        try
        {
            panel->hide();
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

        return;
    }

    if(!was_active)
    {
        dismissed = false;
    }

    if(!dismissed)
    {
        panel->set_position(vec3_t{});
        panel->show();
    }
}

void virtual_keyboard::process_drain()
{
    release_modifier_state();
}

void virtual_keyboard::send_modifier_event(const u32string &key, bool pressed)
{
    input_event_t event;
    event.event_type = pressed ? "key_down" : "key_up";
    event.key = key;
    event.shift = shift;
    event.ctrl = ctrl;
    event.alt = alt;
    event.meta = meta;
    send_event(event);
}

void virtual_keyboard::send_key(const u32string &key, bool shifted, bool controlled, const u32string &text, bool alternate, bool system)
{
    input_event_t event;
    event.event_type = "key_down";
    event.key = key;
    event.text = text;
    event.shift = shifted;
    event.ctrl = controlled;
    event.alt = alternate;
    event.meta = system;
    send_event(event);
    event.event_type = "key_up";
    event.text.clear();
    send_event(event);
}