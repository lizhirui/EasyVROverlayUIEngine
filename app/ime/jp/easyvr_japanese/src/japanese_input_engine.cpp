#include "japanese_input_engine.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/serialization/protocol_key.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace std;

bool japanese_input_engine::is_shift_key(easyvr::keyboard_key_t key)
{
    return ((key == easyvr::keyboard_key_t::shift) || (key == easyvr::keyboard_key_t::left_shift)) || (key == easyvr::keyboard_key_t::right_shift);
}

bool japanese_input_engine::is_plain_text(const easyvr::input_event_t &event)
{
    return (((!event.ctrl && !event.alt) && !event.meta) && !event.text.empty()) && all_of(event.text.begin(), event.text.end(), [](char32_t value)
    {
        return (value >= U' ') && (value != DELETE_CHARACTER);
    });
}

optional<japanese_character_form_t> japanese_input_engine::get_conversion_form(const easyvr::input_event_t &event, easyvr::keyboard_key_t key)
{
    if((event.alt || event.meta) || event.shift)
    {
        return nullopt;
    }

    if(!event.ctrl)
    {
        switch(key)
        {
            case easyvr::keyboard_key_t::f6:
            {
                return japanese_character_form_t::hiragana;
            }

            case easyvr::keyboard_key_t::f7:
            {
                return japanese_character_form_t::full_katakana;
            }

            case easyvr::keyboard_key_t::f8:
            {
                return japanese_character_form_t::half_katakana;
            }

            case easyvr::keyboard_key_t::f9:
            {
                return japanese_character_form_t::full_alphanumeric;
            }

            case easyvr::keyboard_key_t::f10:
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
    return !prepared_text.empty() || composer.has_text();
}

size_t japanese_input_engine::get_consumed_length() const
{
    if(!conversion_query || (candidate_context.selected_candidate >= candidate_context.candidate_list.size()))
    {
        return 0u;
    }

    const auto &candidate = candidate_context.candidate_list[candidate_context.selected_candidate];

    if(candidate.input_start != 0u)
    {
        return 0u;
    }

    size_t result = 0u;

    for(const auto &part : conversion_query->part_list)
    {
        if(part.input_end > candidate.input_end)
        {
            break;
        }

        result = part.text_end;
    }

    return min(result, composer.get_display().size());
}

u32string japanese_input_engine::get_active_display() const
{
    auto text = composer.get_display();
    size_t consumed = get_consumed_length();

    if(consumed != 0u)
    {
        return candidate_context.candidate_list[candidate_context.selected_candidate].text + text.substr(consumed);
    }

    return text;
}

void japanese_input_engine::cancel_conversion()
{
    converter.clear_composition();
    converter.get_commit();
    conversion_query.reset();
    candidate_context = {};
}

void japanese_input_engine::clear_composition()
{
    cancel_conversion();
    prepared_text.clear();
    composer.clear();
}

void japanese_input_engine::learn_candidate(const input_candidate_t &candidate, const u32string &input)
{
    converter.clear_composition();
    converter.set_input(input);

    while(true)
    {
        auto context = converter.get_context();

        for(size_t index = 0u;index < context.candidate_list.size();index++)
        {
            const auto &option = context.candidate_list[index];

            if((option.text == candidate.text) && (option.input_end >= input.size()))
            {
                if(converter.select_candidate(index))
                {
                    converter.commit_composition();
                }

                converter.get_commit();
                converter.clear_composition();
                return;
            }
        }

        if(context.is_last_page || !converter.change_page(false))
        {
            break;
        }
    }

    converter.clear_composition();
    converter.get_commit();
}

bool japanese_input_engine::begin_conversion()
{
    composer.finish_pending(true);
    auto query = composer.get_query();

    if(!query || query->text.empty())
    {
        return false;
    }

    converter.clear_composition();
    converter.set_input(query->text);
    auto context = converter.get_context();

    if(context.candidate_list.empty())
    {
        converter.clear_composition();
        return false;
    }

    conversion_query = move(query);
    candidate_context = move(context);
    candidate_context.selected_candidate = 0u;
    return true;
}

bool japanese_input_engine::cycle_candidate(int32_t direction)
{
    if(!conversion_query)
    {
        return begin_conversion();
    }

    if(direction < 0)
    {
        if(candidate_context.selected_candidate > 0u)
        {
            candidate_context.selected_candidate--;
        }
        else if(change_page(true))
        {
            candidate_context.selected_candidate = candidate_context.candidate_list.size() - size_t{1u};
        }
    }
    else if((candidate_context.selected_candidate + size_t{1u}) < candidate_context.candidate_list.size())
    {
        candidate_context.selected_candidate++;
    }
    else if(!change_page(false))
    {
        auto input = conversion_query->text;
        converter.clear_composition();
        converter.set_input(input);
        candidate_context = converter.get_context();
        candidate_context.selected_candidate = 0u;
    }

    return true;
}

bool japanese_input_engine::process_mode_shortcut(const easyvr::input_event_t &event, easyvr::keyboard_key_t key)
{
    if(event.meta || (event.ctrl && event.alt))
    {
        return false;
    }

    bool toggle = ((!event.ctrl && event.alt) && !event.shift) && (key == easyvr::keyboard_key_t::backquote);

    if(toggle)
    {
        set_ascii_mode(!ascii_mode);
        return true;
    }

    if(key != easyvr::keyboard_key_t::caps_lock)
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

bool japanese_input_engine::process_pressed_key(const easyvr::input_event_t &event, easyvr::keyboard_key_t key)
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

    if(key == easyvr::keyboard_key_t::tab)
    {
        commit_visible();
        return false;
    }

    if((event.ctrl || event.alt) || event.meta)
    {
        bool ctrl_composition = ((event.ctrl && !event.alt) && !event.meta) && has_composition();
        bool deletion_key = ((key == easyvr::keyboard_key_t::backspace) || (key == easyvr::keyboard_key_t::delete_key)) || ((key == easyvr::keyboard_key_t::enter) && !event.shift);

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

    if(key == easyvr::keyboard_key_t::enter)
    {
        return commit_visible();
    }

    if(key == easyvr::keyboard_key_t::backspace)
    {
        if(conversion_query)
        {
            cancel_conversion();
            return true;
        }

        if(composer.erase_previous_character())
        {
            return true;
        }

        if(!prepared_text.empty())
        {
            prepared_text.pop_back();
            return true;
        }

        return composer.has_text();
    }

    if(key == easyvr::keyboard_key_t::delete_key)
    {
        bool composing = has_composition();
        cancel_conversion();
        return composer.erase_next_character() || composing;
    }

    if(key == easyvr::keyboard_key_t::escape)
    {
        if(conversion_query)
        {
            cancel_conversion();
            return true;
        }

        if(composer.has_text())
        {
            composer.clear();
            return true;
        }

        if(!prepared_text.empty())
        {
            prepared_text.clear();
            return true;
        }

        return false;
    }

    if((((key == easyvr::keyboard_key_t::left) || (key == easyvr::keyboard_key_t::right)) || (key == easyvr::keyboard_key_t::home)) || (key == easyvr::keyboard_key_t::end))
    {
        if(!has_composition())
        {
            return false;
        }

        cancel_conversion();

        if(key == easyvr::keyboard_key_t::home)
        {
            composer.set_cursor(0u);
        }
        else if(key == easyvr::keyboard_key_t::end)
        {
            composer.set_cursor(composer.get_display().size());
        }
        else
        {
            composer.move_cursor((key == easyvr::keyboard_key_t::left) ? -1 : 1);
        }

        return true;
    }

    if((key == easyvr::keyboard_key_t::up) || (key == easyvr::keyboard_key_t::down))
    {
        return composer.has_text() && cycle_candidate((key == easyvr::keyboard_key_t::up) ? -1 : 1);
    }

    if((key == easyvr::keyboard_key_t::page_up) || (key == easyvr::keyboard_key_t::page_down))
    {
        return change_page(key == easyvr::keyboard_key_t::page_up);
    }

    if(key == easyvr::keyboard_key_t::space)
    {
        if(!ascii_mode && composer.has_text())
        {
            if(cycle_candidate(1))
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

    if((conversion_query && (event.text.size() == 1u)) && ((event.text.front() >= U'1') && (event.text.front() <= U'9')))
    {
        size_t index = static_cast<size_t>(event.text.front() - U'1');

        if(index < candidate_context.candidate_list.size())
        {
            return select_candidate(index);
        }
    }

    if(!is_plain_text(event))
    {
        return false;
    }

    if(conversion_query)
    {
        select_candidate(candidate_context.selected_candidate);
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

japanese_input_engine::japanese_input_engine(const filesystem::path &resource_directory, const filesystem::path &user_directory) : converter(resource_directory, user_directory, SCHEMA_ID), composer(resource_directory)
{
}

bool japanese_input_engine::select_candidate(size_t index)
{
    if(!conversion_query || (index >= candidate_context.candidate_list.size()))
    {
        return false;
    }

    candidate_context.selected_candidate = index;
    size_t consumed = get_consumed_length();

    if(consumed == 0u)
    {
        return false;
    }

    auto candidate = candidate_context.candidate_list[index];
    auto input = conversion_query->text.substr(0u, candidate.input_end);

    while(!input.empty() && (input.back() == U' '))
    {
        input.pop_back();
    }

    learn_candidate(candidate, input);
    prepared_text += candidate.text;
    composer.remove_prefix(consumed);
    cancel_conversion();
    return true;
}

bool japanese_input_engine::change_page(bool backward)
{
    if(!conversion_query || !converter.change_page(backward))
    {
        return false;
    }

    candidate_context = converter.get_context();
    candidate_context.selected_candidate = 0u;
    return !candidate_context.candidate_list.empty();
}

bool japanese_input_engine::commit_visible()
{
    if(!has_composition())
    {
        return false;
    }

    if(conversion_query)
    {
        select_candidate(candidate_context.selected_candidate);
    }

    commit_buffer += prepared_text + composer.get_display();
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

bool japanese_input_engine::process_key(const easyvr::input_event_t &event)
{
    auto event_type = easyvr::parse_event_type_key(event.event_type);
    bool down = event_type == easyvr::event_type_key_t::key_down;
    bool up = event_type == easyvr::event_type_key_t::key_up;

    if(!down && !up)
    {
        return false;
    }

    auto key = easyvr::parse_keyboard_key(event.key);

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
            bool mode_key = (key == easyvr::keyboard_key_t::caps_lock) || ((key == easyvr::keyboard_key_t::backquote) && (event.alt || found->second.event.alt));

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

input_context_t japanese_input_engine::get_context() const
{
    input_context_t result = candidate_context;
    auto active = get_active_display();
    result.preedit = prepared_text + active;
    result.cursor = prepared_text.size() + composer.get_cursor();

    if(conversion_query && (get_consumed_length() != 0u))
    {
        result.cursor = prepared_text.size() + candidate_context.candidate_list[candidate_context.selected_candidate].text.size();
    }

    result.cursor = min(result.cursor, result.preedit.size());
    result.active_start = prepared_text.size();
    result.active_length = active.size();
    result.underline_active = !active.empty();
    result.highlight_candidate = conversion_query.has_value();
    return result;
}

u32string japanese_input_engine::get_commit()
{
    return exchange(commit_buffer, u32string{});
}

vector<easyvr::input_event_t> japanese_input_engine::release_key_state()
{
    vector<easyvr::input_event_t> result;

    for(const auto &[key, state] : key_state_map)
    {
        if(!state.consumed)
        {
            auto event = state.event;
            event.event_type = easyvr::get_event_type_key(easyvr::event_type_key_t::key_up);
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