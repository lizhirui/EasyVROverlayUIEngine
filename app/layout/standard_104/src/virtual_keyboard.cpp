#include "virtual_keyboard.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/client/connection.h"
#include "easyvr/control/button.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/label.h"
#include "easyvr/control/window.h"
#include "easyvr/serialization/protocol_key.h"
#include "easyvr/render/render_style.h"
#include "easyvr/core/ui_runtime.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <cstddef>

using namespace std;
using namespace easyvr;

class virtual_keyboard::implementation
{
    public:
        static constexpr u32string_view LANGUAGE_COMMAND_PREFIX = U"language_";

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
        shared_ptr<label> layout_caption;
        shared_ptr<label> ime_caption;
        shared_ptr<combobox> layout_selector;
        shared_ptr<combobox> ime_selector;
        shared_ptr<button> layout_select;
        shared_ptr<button> ime_select;
        shared_ptr<label> provider_status;
        vector<provider_info_t> provider_list;
        vector<uint64_t> layout_id_list;
        vector<uint64_t> ime_id_list;
        uint64_t selection_revision = 0u;
        bool refreshing_provider_list = false;
};

virtual_keyboard::virtual_keyboard() : state(make_shared<implementation>())
{
    build_keyboard();
    refresh_keyboard();
}

virtual_keyboard::~virtual_keyboard() = default;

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
    panel->get_control_list().add(key);

    key->on_click += [this](control_base &source, event_data_t &)
    {
        activate_key(source.get_id());
    };

    state->key_map.emplace(key->get_id(), implementation::keyboard_key_t{key_command, key_lower, key_upper, key_language, key_alternate, raw_key, key});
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
    panel->set_position(vec3_t{0.0, -VERTICAL_GAP, DEPTH_OFFSET});
    panel->set_auxiliary(true);
    panel->set_title(translation_table.get_text(U"keyboard_title"));
    panel->set_rect(rectangle_t{0u, 0u, PANEL_LOGICAL_WIDTH, PANEL_LOGICAL_HEIGHT});
    panel->set_physical_scale(PANEL_PHYSICAL_SCALE);
    panel->set_show_close_button(false);
    panel->set_resizable(false);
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
    add_command("key_f1", "F1", "F1", 80, 56, 52, 38);
    add_command("key_f2", "F2", "F2", 136, 56, 52, 38);
    add_command("key_f3", "F3", "F3", 192, 56, 52, 38);
    add_command("key_f4", "F4", "F4", 248, 56, 52, 38);
    add_command("key_f5", "F5", "F5", 316, 56, 52, 38);
    add_command("key_f6", "F6", "F6", 372, 56, 52, 38);
    add_command("key_f7", "F7", "F7", 428, 56, 52, 38);
    add_command("key_f8", "F8", "F8", 484, 56, 52, 38);
    add_command("key_f9", "F9", "F9", 552, 56, 52, 38);
    add_command("key_f10", "F10", "F10", 608, 56, 52, 38);
    add_command("key_f11", "F11", "F11", 664, 56, 52, 38);
    add_command("key_f12", "F12", "F12", 720, 56, 52, 38);
    add_command("key_print_screen", "PrtSc", "PrintScreen", 796, 56, 68, 38);
    add_command("key_scroll_lock", "ScrLk", "ScrollLock", 868, 56, 68, 38);
    add_command("key_pause", "Pause", "Pause", 940, 56, 68, 38);
    add_command("key_cut", "", "cut", 1024, 56, 70, 38, "keyboard_cut");
    add_command("key_copy", "", "copy", 1098, 56, 74, 38, "keyboard_copy");
    add_command("key_paste", "", "paste", 1176, 56, 78, 38, "keyboard_paste");
    add_command("key_hide", "", "hide", 1258, 56, 90, 38, "keyboard_hide");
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
    add_command("language_en", "EN", "language_en", 880u, 212u, 60u);
    add_command("language_zh", "中文", "language_zh", 944u, 212u, 60u);
    add_command("language_ja", "日本語", "language_ja", 1008u, 212u, 60u);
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
    build_provider_selector();
}

void virtual_keyboard::build_provider_selector()
{
    state->layout_caption = make_shared<label>(U"provider_layout_caption");
    state->ime_caption = make_shared<label>(U"provider_ime_caption");
    state->layout_selector = make_shared<combobox>(U"provider_layout_selector");
    state->ime_selector = make_shared<combobox>(U"provider_ime_selector");
    state->layout_select = make_shared<button>(U"provider_layout_select");
    state->ime_select = make_shared<button>(U"provider_ime_select");
    state->provider_status = make_shared<label>(U"provider_status");
    state->layout_caption->set_rect(rectangle_t{12u, 380u, 108u, 36u});
    state->layout_selector->set_rect(rectangle_t{124u, 380u, 400u, 36u});
    state->layout_select->set_rect(rectangle_t{528u, 380u, 120u, 36u});
    state->ime_caption->set_rect(rectangle_t{684u, 380u, 108u, 36u});
    state->ime_selector->set_rect(rectangle_t{796u, 380u, 400u, 36u});
    state->ime_select->set_rect(rectangle_t{1200u, 380u, 148u, 36u});
    state->provider_status->set_rect(rectangle_t{12u, 424u, 1336u, 36u});

    for(const shared_ptr<control> &item : {static_pointer_cast<control>(state->layout_caption), static_pointer_cast<control>(state->ime_caption), static_pointer_cast<control>(state->layout_selector), static_pointer_cast<control>(state->ime_selector), static_pointer_cast<control>(state->layout_select), static_pointer_cast<control>(state->ime_select), static_pointer_cast<control>(state->provider_status)})
    {
        panel->get_control_list().add(item);
    }

    state->layout_selector->on_selection_changed += [this](control_base &, event_data_t &)
    {
        select_provider(input_role_t::layout);
    };

    state->ime_selector->on_selection_changed += [this](control_base &, event_data_t &)
    {
        select_provider(input_role_t::ime);
    };

    state->layout_select->on_click += [this](control_base &, event_data_t &)
    {
        select_provider(input_role_t::layout);
    };

    state->ime_select->on_click += [this](control_base &, event_data_t &)
    {
        select_provider(input_role_t::ime);
    };

    refresh_provider_list(true);
}

void virtual_keyboard::refresh_provider_list(bool force)
{
    if(!force && (state->provider_list == get_provider_list()))
    {
        return;
    }

    state->refreshing_provider_list = true;
    state->provider_list = get_provider_list();
    state->layout_caption->set_text(translation_table.get_text(U"keyboard_layout_provider"));
    state->ime_caption->set_text(translation_table.get_text(U"keyboard_ime_provider"));
    state->layout_select->set_text(translation_table.get_text(U"input_provider_select"));
    state->ime_select->set_text(translation_table.get_text(U"input_provider_select"));

    for(auto selected_role : {input_role_t::layout, input_role_t::ime})
    {
        auto &selector = (selected_role == input_role_t::layout) ? state->layout_selector : state->ime_selector;
        auto &id_list = (selected_role == input_role_t::layout) ? state->layout_id_list : state->ime_id_list;
        auto &select = (selected_role == input_role_t::layout) ? state->layout_select : state->ime_select;
        uint64_t previous_id = 0u;
        int64_t previous_index = selector->get_selected_index();

        if((previous_index >= 0) && (static_cast<size_t>(previous_index) < id_list.size()))
        {
            previous_id = id_list[static_cast<size_t>(previous_index)];
        }

        vector<u32string> caption_list;
        int64_t selected_index = -1;
        id_list.clear();

        for(const auto &provider : state->provider_list)
        {
            if(provider.role != selected_role)
            {
                continue;
            }

            const auto *status_key = (provider.state == input_provider_state_t::running) ? U"input_provider_running" : ((provider.state == input_provider_state_t::starting) ? U"input_provider_starting" : U"input_provider_stopped");
            auto name = provider.name.empty() ? convert_str_to_u32str(to_string(provider.id)) : provider.name;
            caption_list.push_back((name + U" · ") + translation_table.get_text(status_key));

            if(provider.active || ((selected_index < 0) && (provider.id == previous_id)))
            {
                selected_index = static_cast<int64_t>(id_list.size());
            }

            id_list.push_back(provider.id);
        }

        bool available = !id_list.empty();

        if(!available)
        {
            caption_list.push_back(translation_table.get_text(U"input_provider_empty"));
        }

        selector->set_item_list(caption_list);
        selector->set_selected_index((selected_index < 0) ? int64_t{0} : selected_index);
        selector->set_enabled(available);
        select->set_enabled(available);
    }

    state->refreshing_provider_list = false;
}

void virtual_keyboard::select_provider(input_role_t selected_role)
{
    if((((state->refreshing_provider_list || !get_state().active) || get_draining()) || physical) || !panel->get_visible())
    {
        return;
    }

    const auto &selector = (selected_role == input_role_t::layout) ? state->layout_selector : state->ime_selector;
    const auto &id_list = (selected_role == input_role_t::layout) ? state->layout_id_list : state->ime_id_list;
    int64_t index = selector->get_selected_index();

    if((index < 0) || (static_cast<size_t>(index) >= id_list.size()))
    {
        return;
    }

    uint64_t id = id_list[static_cast<size_t>(index)];
    release_modifier_state();
    state->provider_status->set_text(U"");
    state->selection_revision++;
    uint64_t selection_revision = state->selection_revision;
    weak_ptr<implementation> weak_state = state;

    try
    {
        ui_runtime::get_current().get_connection().send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_select)}, {get_common_key(common_key_t::provider_id), id}}, [weak_state, selection_revision](const json &response)
        {
            auto current_state = weak_state.lock();

            if((current_state == nullptr) || (current_state->selection_revision != selection_revision))
            {
                return;
            }

            bool selected = (response.value(get_response_key(response_key_t::ok), json(false)) == json(true)) && (response.value(get_response_key(response_key_t::value), json(nullptr)) == json(true));
            current_state->provider_status->set_text(selected ? U"" : language_pack::get_current().get_text(U"input_provider_select_failed"));
        });
    }
    catch(const exception &)
    {
        state->provider_status->set_text(translation_table.get_text(U"input_provider_select_failed"));
    }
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

    for(const shared_ptr<text_control> &item : {static_pointer_cast<text_control>(state->layout_caption), static_pointer_cast<text_control>(state->ime_caption), static_pointer_cast<text_control>(state->layout_selector), static_pointer_cast<text_control>(state->ime_selector), static_pointer_cast<text_control>(state->layout_select), static_pointer_cast<text_control>(state->ime_select), static_pointer_cast<text_control>(state->provider_status)})
    {
        item->set_font(face);
    }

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

void virtual_keyboard::set_language(const u32string &code)
{
    u32string language = code.starts_with(U"zh") ? U"zh" : (code.starts_with(U"ja") ? U"ja" : U"en");

    if(convert_str_to_u32str(translation_table.get_code()) == language)
    {
        return;
    }

    translation_table.select_language(language);
    panel->set_title(translation_table.get_text(U"keyboard_title"));
    refresh_keyboard();
    refresh_provider_list(true);
}

void virtual_keyboard::hide_keyboard()
{
    dismissed = true;
    release_modifier_state();
    panel->hide();
}

void virtual_keyboard::release_modifier_state(bool send_release)
{
    bool changed = ((shift || ctrl) || alt) || meta;

    if(shift)
    {
        shift = false;

        if(send_release)
        {
            send_modifier_event(U"Shift", false);
        }
    }

    if(ctrl)
    {
        ctrl = false;

        if(send_release)
        {
            send_modifier_event(U"Ctrl", false);
        }
    }

    if(alt)
    {
        alt = false;

        if(send_release)
        {
            send_modifier_event(U"Alt", false);
        }
    }

    if(meta)
    {
        meta = false;

        if(send_release)
        {
            send_modifier_event(U"Meta", false);
        }
    }

    if(changed)
    {
        refresh_keyboard();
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

    if(key.command.starts_with(implementation::LANGUAGE_COMMAND_PREFIX))
    {
        set_language(key.command.substr(implementation::LANGUAGE_COMMAND_PREFIX.size()));
        return;
    }

    if(key.command == U"Shift")
    {
        shift = !shift;
        send_modifier_event(U"Shift", shift);
        refresh_keyboard();
        return;
    }

    if(key.command == U"CapsLock")
    {
        capital_lock = !capital_lock;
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

    if(key.command == U"hide")
    {
        hide_keyboard();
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

    if(!active)
    {
        release_modifier_state(false);
        dismissed = false;
        panel->hide();
        return;
    }

    if(!was_active)
    {
        dismissed = false;
    }

    refresh_provider_list();

    if(!dismissed)
    {
        panel->set_position(vec3_t{0.0, -VERTICAL_GAP, DEPTH_OFFSET});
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