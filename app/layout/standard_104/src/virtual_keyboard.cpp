#include "virtual_keyboard.h"
#include "application_support.h"
#include "standard_104_ui.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <unordered_map>

using namespace std;
using namespace easyvrui;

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
            uint32_t normal_background_color;
        };

        unordered_map<uint64_t, keyboard_key_t> key_map;
        u32string system_language;
        font_t default_font;
};

class virtual_keyboard::keyboard_window : public standard_104_ui
{
    public:
        explicit keyboard_window(const u32string &name) : standard_104_ui(name)
        {
        }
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
        panel->close(true);
    }
    catch(...)
    {
    }
}

font_t virtual_keyboard::get_keyboard_font() const
{
    auto result = state->default_font;
    result.family = translation_table.get_text(U"keyboard_font");
    result.size = uniform_font_size;
    return result;
}

void virtual_keyboard::add_key(const char *name, const char *language_key, const char *lower, const char *upper, const char *command, const char *alternate)
{
    u32string key_name = keyboard_layout_support::convert_str_to_u32str(name);
    u32string key_language = keyboard_layout_support::convert_str_to_u32str(language_key);
    u32string key_lower = keyboard_layout_support::convert_str_to_u32str(lower);
    u32string key_upper = keyboard_layout_support::convert_str_to_u32str(upper);
    u32string key_command = keyboard_layout_support::convert_str_to_u32str(command);
    u32string key_alternate = keyboard_layout_support::convert_str_to_u32str(alternate);
    u32string raw_key = key_name.starts_with(U"key_numpad_") ? key_name.substr(4u) : key_lower;
    auto &slot = panel->get_control_list()[U"blank_" + key_name];
    size_t index = panel->get_control_list().get_index(slot);
    auto key = make_shared<button>(key_name);
    key->set_rect(slot.get_rect());
    key->set_text(key_language.empty() ? key_lower : translation_table.get_text(key_language));
    key->set_font(get_keyboard_font());
    key->set_background_color(KEY_BACKGROUND_COLOR);
    auto placeholder = panel->get_control_list().remove(slot);
    placeholder->dispose();
    panel->get_control_list().insert(index, key);

    key->on_click += [this](control_base &source, event_args_t &)
    {
        auto &clicked_key = static_cast<button &>(source);
        clicked_key.set_tooltip_text({});

        try
        {
            activate_key(source.get_id());
        }
        catch(const exception &error)
        {
            clicked_key.set_tooltip_text(get_user_error_message(error));
        }
    };

    state->key_map.emplace(key->get_id(), implementation::keyboard_key_t{key_command, key_lower, key_upper, key_language, key_alternate, raw_key, key, key->get_background_color()});
}

void virtual_keyboard::build_keyboard()
{
    panel = make_shared<keyboard_window>(VIRTUAL_KEYBOARD_NAME);
    panel->set_auxiliary(true);
    state->default_font.size = KEY_FONT_SIZE;

    panel->on_hidden += [this](control_base &, event_args_t &)
    {
        if((get_state().active) && !physical)
        {
            dismissed = true;
        }

        release_modifier_state();
    };

    panel->on_closing += [this](control_base &, cancel_event_args_t &event)
    {
        event.cancel = true;
        hide_keyboard();
    };

    add_key("key_escape", "", "Esc", "", "Escape", "");
    add_key("key_f1", "", "F1", "", "F1", "");
    add_key("key_f2", "", "F2", "", "F2", "");
    add_key("key_f3", "", "F3", "", "F3", "");
    add_key("key_f4", "", "F4", "", "F4", "");
    add_key("key_f5", "", "F5", "", "F5", "");
    add_key("key_f6", "", "F6", "", "F6", "");
    add_key("key_f7", "", "F7", "", "F7", "");
    add_key("key_f8", "", "F8", "", "F8", "");
    add_key("key_f9", "", "F9", "", "F9", "");
    add_key("key_f10", "", "F10", "", "F10", "");
    add_key("key_f11", "", "F11", "", "F11", "");
    add_key("key_f12", "", "F12", "", "F12", "");
    add_key("key_print_screen", "", "PrtSc", "", "PrintScreen", "");
    add_key("key_scroll_lock", "", "ScrLk", "", "ScrollLock", "");
    add_key("key_pause", "", "Pause", "", "Pause", "");
    add_key("key_cut", "keyboard_cut", "", "", "cut", "");
    add_key("key_copy", "keyboard_copy", "", "", "copy", "");
    add_key("key_paste", "keyboard_paste", "", "", "paste", "");
    add_key("key_grave", "", "`", "~", "text", "");
    add_key("key_1", "", "1", "!", "text", "");
    add_key("key_2", "", "2", "@", "text", "");
    add_key("key_3", "", "3", "#", "text", "");
    add_key("key_4", "", "4", "$", "text", "");
    add_key("key_5", "", "5", "%", "text", "");
    add_key("key_6", "", "6", "^", "text", "");
    add_key("key_7", "", "7", "&", "text", "");
    add_key("key_8", "", "8", "*", "text", "");
    add_key("key_9", "", "9", "(", "text", "");
    add_key("key_0", "", "0", ")", "text", "");
    add_key("key_minus", "", "-", "_", "text", "");
    add_key("key_equals", "", "=", "+", "text", "");
    add_key("key_backspace", "", "Backspace", "", "Backspace", "");
    add_key("key_tab", "", "Tab", "", "Tab", "");
    add_key("key_q", "", "q", "Q", "text", "");
    add_key("key_w", "", "w", "W", "text", "");
    add_key("key_e", "", "e", "E", "text", "");
    add_key("key_r", "", "r", "R", "text", "");
    add_key("key_t", "", "t", "T", "text", "");
    add_key("key_y", "", "y", "Y", "text", "");
    add_key("key_u", "", "u", "U", "text", "");
    add_key("key_i", "", "i", "I", "text", "");
    add_key("key_o", "", "o", "O", "text", "");
    add_key("key_p", "", "p", "P", "text", "");
    add_key("key_left_bracket", "", "[", "{", "text", "");
    add_key("key_right_bracket", "", "]", "}", "text", "");
    add_key("key_backslash", "", "\\", "|", "text", "");
    add_key("key_caps", "", "Caps", "", "CapsLock", "");
    add_key("key_a", "", "a", "A", "text", "");
    add_key("key_s", "", "s", "S", "text", "");
    add_key("key_d", "", "d", "D", "text", "");
    add_key("key_f", "", "f", "F", "text", "");
    add_key("key_g", "", "g", "G", "text", "");
    add_key("key_h", "", "h", "H", "text", "");
    add_key("key_j", "", "j", "J", "text", "");
    add_key("key_k", "", "k", "K", "text", "");
    add_key("key_l", "", "l", "L", "text", "");
    add_key("key_semicolon", "", ";", ":", "text", "");
    add_key("key_quote", "", "'", "\"", "text", "");
    add_key("key_enter", "", "Enter", "", "Enter", "");
    add_key("key_left_shift", "", "Shift", "", "Shift", "");
    add_key("key_z", "", "z", "Z", "text", "");
    add_key("key_x", "", "x", "X", "text", "");
    add_key("key_c", "", "c", "C", "text", "");
    add_key("key_v", "", "v", "V", "text", "");
    add_key("key_b", "", "b", "B", "text", "");
    add_key("key_n", "", "n", "N", "text", "");
    add_key("key_m", "", "m", "M", "text", "");
    add_key("key_comma", "", ",", "<", "text", "");
    add_key("key_period", "", ".", ">", "text", "");
    add_key("key_slash", "", "/", "?", "text", "");
    add_key("key_right_shift", "", "Shift", "", "Shift", "");
    add_key("key_left_ctrl", "", "Ctrl", "", "Ctrl", "");
    add_key("key_left_win", "", "Win", "", "Meta", "");
    add_key("key_left_alt", "", "Alt", "", "Alt", "");
    add_key("key_space", "", "Space", "", "Space", "");
    add_key("key_right_alt", "", "Alt", "", "Alt", "");
    add_key("key_right_win", "", "Win", "", "Meta", "");
    add_key("key_menu", "", "Menu", "", "Menu", "");
    add_key("key_right_ctrl", "", "Ctrl", "", "Ctrl", "");
    add_key("key_insert", "", "Ins", "", "Insert", "");
    add_key("key_home", "", "Home", "", "Home", "");
    add_key("key_page_up", "", "PgUp", "", "PageUp", "");
    add_key("key_delete", "", "Del", "", "Delete", "");
    add_key("key_end", "", "End", "", "End", "");
    add_key("key_page_down", "", "PgDn", "", "PageDown", "");
    add_key("key_up", "", "Up", "", "Up", "");
    add_key("key_left", "", "Left", "", "Left", "");
    add_key("key_down", "", "Down", "", "Down", "");
    add_key("key_right", "", "Right", "", "Right", "");
    add_key("key_num_lock", "", "Num", "", "NumLock", "");
    add_key("key_numpad_divide", "", "/", "/", "text", "");
    add_key("key_numpad_multiply", "", "*", "*", "text", "");
    add_key("key_numpad_subtract", "", "-", "-", "text", "");
    add_key("key_numpad_7", "", "7", "7", "numpad", "Home");
    add_key("key_numpad_8", "", "8", "8", "numpad", "Up");
    add_key("key_numpad_9", "", "9", "9", "numpad", "PageUp");
    add_key("key_numpad_add", "", "+", "+", "text", "");
    add_key("key_numpad_4", "", "4", "4", "numpad", "Left");
    add_key("key_numpad_5", "", "5", "5", "numpad", "Clear");
    add_key("key_numpad_6", "", "6", "6", "numpad", "Right");
    add_key("key_numpad_1", "", "1", "1", "numpad", "End");
    add_key("key_numpad_2", "", "2", "2", "numpad", "Down");
    add_key("key_numpad_3", "", "3", "3", "numpad", "PageDown");
    add_key("key_numpad_enter", "", "Enter", "", "Enter", "");
    add_key("key_numpad_0", "", "0", "0", "numpad", "Insert");
    add_key("key_numpad_decimal", "", ".", ".", "numpad", "Delete");
}

void virtual_keyboard::refresh_keyboard()
{
    uniform_font_size = state->default_font.size;

    for(const auto &entry : state->key_map)
    {
        const auto &key = entry.second;
        const auto &item = key.control;
        auto caption = key.language_key.empty() ? key.lower : translation_table.get_text(key.language_key);

        while(uniform_font_size > 1u)
        {
            auto face = get_keyboard_font();
            double label_width = measure_text(caption, face);

            if(key.command == U"text")
            {
                label_width = max(label_width, measure_text(key.upper, face));
            }
            else if(key.command == U"numpad")
            {
                label_width = max(label_width, measure_text(key.alternate, face));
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
        else if((key.command == U"numpad") && (num_lock == shift))
        {
            caption = key.alternate;
        }

        bool selected = ((((((key.command == U"Shift") && shift) || ((key.command == U"CapsLock") && capital_lock)) || ((key.command == U"Ctrl") && ctrl)) || ((key.command == U"Alt") && alt)) || ((key.command == U"Meta") && meta)) || ((key.command == U"NumLock") && num_lock);
        uint32_t background = selected ? render_style::SELECTED_ITEM_BACKGROUND_COLOR : key.normal_background_color;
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
    auto language = keyboard_layout_support::convert_str_to_u32str(easyvrui::get_preferred_ui_language());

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
        release_modifier_state();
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
        release_modifier_state();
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