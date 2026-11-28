#include "japanese_input_engine.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace std;

bool japanese_input_engine::is_shift_key(easyvrui::keyboard_key_t key)
{
    return ((key == easyvrui::keyboard_key_t::shift) || (key == easyvrui::keyboard_key_t::left_shift)) || (key == easyvrui::keyboard_key_t::right_shift);
}

bool japanese_input_engine::is_plain_text(const easyvrui::input_event_t &event)
{
    return (((!event.ctrl && !event.alt) && !event.meta) && !event.text.empty()) && all_of(event.text.begin(), event.text.end(), [](char32_t value)
    {
        return (value >= U' ') && (value != DELETE_CHARACTER);
    });
}

optional<japanese_character_form_t> japanese_input_engine::get_conversion_form(const easyvrui::input_event_t &event, easyvrui::keyboard_key_t key)
{
    if((event.alt || event.meta) || event.shift)
    {
        return nullopt;
    }

    if(!event.ctrl)
    {
        switch(key)
        {
            case easyvrui::keyboard_key_t::f6:
            {
                return japanese_character_form_t::hiragana;
            }

            case easyvrui::keyboard_key_t::f7:
            {
                return japanese_character_form_t::full_katakana;
            }

            case easyvrui::keyboard_key_t::f8:
            {
                return japanese_character_form_t::half_katakana;
            }

            case easyvrui::keyboard_key_t::f9:
            {
                return japanese_character_form_t::full_alphanumeric;
            }

            case easyvrui::keyboard_key_t::f10:
            {
                return japanese_character_form_t::half_alphanumeric;
            }

            default:
            {
                return nullopt;
            }
        }
    }

    if(event.key.size() != 1u)
    {
        return nullopt;
    }

    char32_t character = event.key.front();

    if((character >= FIRST_UPPERCASE) && (character <= LAST_UPPERCASE))
    {
        character = static_cast<char32_t>(character + CASE_OFFSET);
    }

    switch(character)
    {
        case U'u':
        {
            return japanese_character_form_t::hiragana;
        }

        case U'i':
        {
            return japanese_character_form_t::full_katakana;
        }

        case U'o':
        {
            return japanese_character_form_t::half_katakana;
        }

        case U'p':
        {
            return japanese_character_form_t::full_alphanumeric;
        }

        case U't':
        {
            return japanese_character_form_t::half_alphanumeric;
        }

        default:
        {
            return nullopt;
        }
    }
}

bool japanese_input_engine::has_composition() const
{
    return composer.has_text() || !confirmed_prefix.empty();
}

u32string japanese_input_engine::get_active_display() const
{
    if(segment_list.empty())
    {
        return composer.get_display();
    }

    u32string result;

    for(const auto &segment : segment_list)
    {
        result += segment.text;
    }

    return result;
}

void japanese_input_engine::cancel_conversion()
{
    segment_list.clear();
    prediction_reading.clear();
    option_list.clear();
    selected = 0u;
    focus = 0u;
}

void japanese_input_engine::clear_composition()
{
    cancel_conversion();
    composer.clear();
    confirmed_prefix.clear();
}

void japanese_input_engine::refresh_prediction()
{
    if(!segment_list.empty())
    {
        return;
    }

    auto reading = composer.get_reading();

    if(reading == prediction_reading)
    {
        return;
    }

    prediction_reading = reading;
    option_list.clear();
    selected = 0u;

    if(reading.empty())
    {
        return;
    }

    auto path = converter.decode_reading(reading, PAGE_SIZE, option_list);
    u32string best;

    for(const auto &segment : path)
    {
        best += segment.text;
    }

    erase(option_list, best);
    option_list.insert(option_list.begin(), best);
    converter.append_prediction(reading, option_list);
    converter.rank_candidate(reading, option_list);
}

void japanese_input_engine::refresh_focus()
{
    auto &segment = segment_list[focus];
    option_list.clear();
    uint16_t left = (focus == 0u) ? uint16_t{0u} : segment_list[focus - 1u].right;
    uint16_t right = ((focus + 1u) == segment_list.size()) ? uint16_t{0u} : segment_list[focus + 1u].left;
    converter.decode_reading(segment.reading, CANDIDATE_LIMIT, option_list, left, right);
    converter.append_homophone(segment.reading, left, right, option_list);
    erase(option_list, segment.text);
    option_list.insert(option_list.begin(), segment.text);
    auto katakana = segment.reading;

    for(auto &c : katakana)
    {
        if((c >= U'ぁ') && (c <= U'ゖ'))
        {
            c += U'ァ' - U'ぁ';
        }
    }

    for(const auto &fallback : {segment.reading, katakana})
    {
        if(find(option_list.begin(), option_list.end(), fallback) == option_list.end())
        {
            option_list.push_back(fallback);
        }
    }

    if(!segment.confirmed && !segment.edited)
    {
        converter.rank_candidate(segment.reading, option_list);
    }

    set_selection(0u);
}

bool japanese_input_engine::begin_conversion()
{
    composer.finish_pending(true);
    vector<u32string> unused;
    segment_list = converter.decode_reading(composer.get_reading(), 0u, unused);
    focus = 0u;

    if(segment_list.empty())
    {
        return false;
    }

    refresh_focus();
    return true;
}

void japanese_input_engine::move_focus(bool backward, bool resize)
{
    if(!resize)
    {
        focus = backward ? (focus - min(focus, size_t{1u})) : min(focus + 1u, segment_list.size() - 1u);
        refresh_focus();
        return;
    }

    u32string remainder;

    for(size_t index = focus;index < segment_list.size();index++)
    {
        remainder += segment_list[index].reading;
    }

    size_t length = segment_list[focus].reading.size();

    if((backward && (length == 1u)) || (!backward && (length == remainder.size())))
    {
        return;
    }

    length = backward ? (length - 1u) : (length + 1u);
    segment_list.resize(focus);
    uint16_t left = segment_list.empty() ? uint16_t{0u} : segment_list.back().right;
    vector<u32string> unused;
    auto part = converter.decode_reading(remainder.substr(0u, length), 0u, unused, left);
    conversion_segment_t segment{remainder.substr(0u, length), {}, part.front().left, part.back().right, false};

    for(const auto &piece : part)
    {
        segment.text += piece.text;
    }

    auto suffix = converter.decode_reading(remainder.substr(length), 0u, unused, segment.right);
    segment_list.push_back(move(segment));
    segment_list.insert(segment_list.end(), suffix.begin(), suffix.end());
    refresh_focus();
}

void japanese_input_engine::set_selection(size_t index)
{
    selected = index;

    if(!segment_list.empty())
    {
        segment_list[focus].text = option_list[selected];
    }
}

bool japanese_input_engine::cycle_candidate(int32_t direction)
{
    if(segment_list.empty())
    {
        return begin_conversion();
    }

    set_selection((direction < 0) ? (((selected + option_list.size()) - 1u) % option_list.size()) : ((selected + 1u) % option_list.size()));
    return true;
}

bool japanese_input_engine::process_mode_shortcut(const easyvrui::input_event_t &event, easyvrui::keyboard_key_t key)
{
    if(event.meta || (event.ctrl && event.alt))
    {
        return false;
    }

    bool toggle = ((!event.ctrl && event.alt) && !event.shift) && (key == easyvrui::keyboard_key_t::backquote);

    if(toggle)
    {
        set_ascii_mode(!ascii_mode);
        return true;
    }

    if(key != easyvrui::keyboard_key_t::caps_lock)
    {
        return false;
    }

    japanese_character_form_t form = japanese_character_form_t::hiragana;

    if((event.ctrl && !event.alt) && !event.shift)
    {
        set_ascii_mode(false);
    }
    else if((event.alt && !event.ctrl) && !event.shift)
    {
        set_ascii_mode(false);
        form = japanese_character_form_t::full_katakana;
    }
    else if((event.shift && !event.ctrl) && !event.alt)
    {
        set_ascii_mode(true);
        return true;
    }
    else
    {
        return false;
    }

    cancel_conversion();
    composer.set_katakana_mode(form == japanese_character_form_t::full_katakana);
    composer.convert_character_form(form);
    return true;
}

bool japanese_input_engine::process_pressed_key(const easyvrui::input_event_t &event, easyvrui::keyboard_key_t key)
{
    if(is_shift_key(key))
    {
        shift_armed = true;
        shift_used = ((event.ctrl || event.alt) || event.meta) || !key_state_map.empty();
        return true;
    }

    if(shift_armed)
    {
        shift_used = true;
    }

    if(process_mode_shortcut(event, key))
    {
        return true;
    }

    auto form = get_conversion_form(event, key);

    if(form && has_composition())
    {
        cancel_conversion();
        composer.convert_character_form(*form);
        return true;
    }

    if(key == easyvrui::keyboard_key_t::tab)
    {
        commit_visible();
        return false;
    }

    if((event.ctrl || event.alt) || event.meta)
    {
        bool ctrl_composition = ((event.ctrl && !event.alt) && !event.meta) && has_composition();
        bool deletion_key = ((key == easyvrui::keyboard_key_t::backspace) || (key == easyvrui::keyboard_key_t::delete_key)) || ((key == easyvrui::keyboard_key_t::enter) && !event.shift);

        if((ctrl_composition && !event.shift) && (event.key.size() == 1u))
        {
            if((event.key.front() == U'm') || (event.key.front() == U'M'))
            {
                return commit_visible();
            }
        }

        if(!ctrl_composition || !deletion_key)
        {
            if(ctrl_composition && (event.key.size() == 1u))
            {
                char32_t shortcut = event.key.front();

                if(((shortcut == U'v') || (shortcut == U'V')) || ((shortcut == U'x') || (shortcut == U'X')))
                {
                    commit_visible();
                }
            }

            return false;
        }
    }

    if(key == easyvrui::keyboard_key_t::enter)
    {
        return commit_visible();
    }

    if((key == easyvrui::keyboard_key_t::backspace) || (key == easyvrui::keyboard_key_t::escape))
    {
        if(!segment_list.empty())
        {
            cancel_conversion();
            return true;
        }

        if(composer.erase_previous_character())
        {
            return true;
        }

        if(!confirmed_prefix.empty())
        {
            confirmed_prefix.pop_back();
            return true;
        }

        return composer.has_text();
    }

    if(key == easyvrui::keyboard_key_t::delete_key)
    {
        bool composing = has_composition();
        cancel_conversion();
        return composer.erase_next_character() || composing;
    }

    if((((key == easyvrui::keyboard_key_t::left) || (key == easyvrui::keyboard_key_t::right)) || (key == easyvrui::keyboard_key_t::home)) || (key == easyvrui::keyboard_key_t::end))
    {
        if(!has_composition())
        {
            return false;
        }

        if(!segment_list.empty() && ((key == easyvrui::keyboard_key_t::left) || (key == easyvrui::keyboard_key_t::right)))
        {
            move_focus(key == easyvrui::keyboard_key_t::left, event.shift);
            return true;
        }

        cancel_conversion();

        if(key == easyvrui::keyboard_key_t::home)
        {
            composer.set_cursor(0u);
        }
        else if(key == easyvrui::keyboard_key_t::end)
        {
            composer.set_cursor(composer.get_display().size());
        }
        else
        {
            composer.move_cursor((key == easyvrui::keyboard_key_t::left) ? -1 : 1);
        }

        return true;
    }

    if((key == easyvrui::keyboard_key_t::up) || (key == easyvrui::keyboard_key_t::down))
    {
        return composer.has_text() && cycle_candidate((key == easyvrui::keyboard_key_t::up) ? -1 : 1);
    }

    if((key == easyvrui::keyboard_key_t::page_up) || (key == easyvrui::keyboard_key_t::page_down))
    {
        return change_page(key == easyvrui::keyboard_key_t::page_up);
    }

    if(key == easyvrui::keyboard_key_t::space)
    {
        if(!ascii_mode && composer.has_text())
        {
            if(cycle_candidate(event.shift ? -1 : 1))
            {
                return true;
            }

            commit_visible();
        }
        else
        {
            commit_visible();
        }

        commit_buffer += U' ';
        return true;
    }

    if((has_composition() && (event.text.size() == 1u)) && ((event.text.front() >= U'1') && (event.text.front() <= U'9')))
    {
        size_t index = static_cast<size_t>(event.text.front() - U'1');

        if(select_candidate(index))
        {
            return true;
        }
    }

    if(!is_plain_text(event))
    {
        return false;
    }

    if(!segment_list.empty())
    {
        commit_visible();
    }

    if(ascii_mode)
    {
        commit_buffer += event.text;
    }
    else
    {
        composer.insert_text(event.text);
    }

    return true;
}

japanese_input_engine::japanese_input_engine(const filesystem::path &resource_directory, const filesystem::path &user_directory) : converter(resource_directory, user_directory), composer(resource_directory)
{
}

bool japanese_input_engine::select_candidate(size_t index)
{
    refresh_prediction();
    size_t absolute = ((selected / PAGE_SIZE) * PAGE_SIZE) + index;

    if((index >= PAGE_SIZE) || (absolute >= option_list.size()))
    {
        return false;
    }

    set_selection(absolute);

    if(segment_list.empty())
    {
        converter.learn_candidate(prediction_reading, option_list[selected]);
        confirmed_prefix += option_list[selected];
        composer.remove_prefix(composer.get_determined_length());
        cancel_conversion();

        if(!composer.has_text())
        {
            commit_visible();
        }

        return true;
    }

    auto &segment = segment_list[focus];
    segment.confirmed = true;

    for(size_t offset = 1u;offset < segment_list.size();offset++)
    {
        size_t next = (focus + offset) % segment_list.size();

        if(!segment_list[next].confirmed)
        {
            focus = next;
            refresh_focus();
            return true;
        }
    }

    return commit_visible();
}

bool japanese_input_engine::change_page(bool backward)
{
    refresh_prediction();
    size_t start = (selected / PAGE_SIZE) * PAGE_SIZE;

    if((backward && (start == 0u)) || (!backward && ((start + PAGE_SIZE) >= option_list.size())))
    {
        return false;
    }

    if(!segment_list.empty())
    {
        segment_list[focus].edited = true;
    }

    set_selection(backward ? (start - PAGE_SIZE) : (start + PAGE_SIZE));
    return true;
}

bool japanese_input_engine::commit_visible()
{
    if(!has_composition())
    {
        return false;
    }

    commit_buffer += confirmed_prefix + get_active_display();

    for(const auto &segment : segment_list)
    {
        if(segment.confirmed || segment.edited)
        {
            converter.learn_candidate(segment.reading, segment.text);
        }
    }

    clear_composition();
    return true;
}

void japanese_input_engine::set_ascii_mode(bool enabled)
{
    if(ascii_mode != enabled)
    {
        commit_visible();
        ascii_mode = enabled;
    }
}

bool japanese_input_engine::get_ascii_mode() const
{
    return ascii_mode;
}

bool japanese_input_engine::process_key(const easyvrui::input_event_t &event)
{
    auto event_type = event.get_type();
    bool down = event_type == easyvrui::input_event_type_t::key_down;
    bool up = event_type == easyvrui::input_event_type_t::key_up;

    if(!down && !up)
    {
        return false;
    }

    auto key = easyvrui::parse_keyboard_key(event.key);

    if(event.key.empty())
    {
        if(down && !event.text.empty())
        {
            return process_pressed_key(event, key);
        }

        return true;
    }

    auto found = key_state_map.find(event.key);

    if(up)
    {
        if(found == key_state_map.end())
        {
            return false;
        }

        bool consumed = found->second.consumed;
        key_state_map.erase(found);

        if(is_shift_key(key))
        {
            bool another_shift = any_of(key_state_map.begin(), key_state_map.end(), [](const auto &entry)
            {
                return is_shift_key(entry.second.key);
            });

            if(!another_shift)
            {
                if((shift_armed && !shift_used) && ((!event.ctrl && !event.alt) && !event.meta))
                {
                    set_ascii_mode(!ascii_mode);
                }

                shift_armed = false;
                shift_used = false;
            }
        }

        return consumed;
    }

    if(found != key_state_map.end())
    {
        if(found->second.consumed && !is_shift_key(key))
        {
            bool mode_key = (key == easyvrui::keyboard_key_t::caps_lock) || ((key == easyvrui::keyboard_key_t::backquote) && (event.alt || found->second.event.alt));

            if(!mode_key)
            {
                process_pressed_key(event, key);
            }
        }

        return found->second.consumed;
    }

    bool consumed = process_pressed_key(event, key);
    key_state_map.emplace(event.key, key_state_t{event, key, consumed});
    return consumed;
}

input_context_t japanese_input_engine::get_context()
{
    refresh_prediction();
    input_context_t result;
    result.preedit = confirmed_prefix + get_active_display();
    result.active_start = confirmed_prefix.size();
    result.cursor = result.active_start + composer.get_cursor();
    result.active_length = result.preedit.size() - result.active_start;

    if(!confirmed_prefix.empty())
    {
        result.confirmed_range_list.emplace_back(0u, confirmed_prefix.size());
    }

    result.underline_active = !result.preedit.empty();
    result.highlight_candidate = !segment_list.empty();

    if(!segment_list.empty())
    {
        size_t offset = confirmed_prefix.size();

        for(const auto &segment : segment_list)
        {
            if(segment.confirmed)
            {
                result.confirmed_range_list.emplace_back(offset, segment.text.size());
            }

            offset += segment.text.size();
        }

        for(size_t index = 0u;index < focus;index++)
        {
            result.active_start += segment_list[index].text.size();
        }

        result.active_length = segment_list[focus].text.size();
        result.cursor = result.active_start + result.active_length;
    }

    result.page = selected / PAGE_SIZE;
    result.selected_candidate = selected % PAGE_SIZE;
    size_t start = result.page * PAGE_SIZE;
    size_t end = min(start + PAGE_SIZE, option_list.size());
    result.is_last_page = end == option_list.size();

    for(size_t index = start;index < end;index++)
    {
        result.candidate_list.push_back({option_list[index], {}});
    }

    return result;
}

u32string japanese_input_engine::get_commit()
{
    return exchange(commit_buffer, u32string{});
}

vector<easyvrui::input_event_t> japanese_input_engine::release_key_state()
{
    vector<easyvrui::input_event_t> result;

    for(const auto &[key, state] : key_state_map)
    {
        if(!state.consumed)
        {
            auto event = state.event;
            event.event_type = "key_up";
            event.text.clear();
            event.shift = false;
            event.ctrl = false;
            event.alt = false;
            event.meta = false;
            result.push_back(move(event));
        }
    }

    key_state_map.clear();
    shift_armed = false;
    shift_used = false;
    return result;
}

void japanese_input_engine::clear()
{
    clear_composition();
    key_state_map.clear();
    shift_armed = false;
    shift_used = false;
}