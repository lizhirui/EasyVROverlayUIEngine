#include "rime_ime.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/input/input_provider.h"
#include "easyvr/serialization/protocol_key.h"
#include <cstddef>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

using namespace std;

void rime_ime::refresh_context()
{
    panel->set_context(engine.get_context(), engine.get_ascii_mode());
}

bool rime_ime::submit_commit()
{
    auto text = engine.get_commit();

    if(text.empty())
    {
        return false;
    }

    commit_text(text);
    return true;
}

void rime_ime::commit_visible_composition()
{
    submit_commit();
    auto context = engine.get_context();

    if(!context.preedit.empty())
    {
        if(engine.commit_composition())
        {
            submit_commit();
        }
        else
        {
            engine.clear_composition();
            engine.get_commit();
            commit_text(context.preedit);
        }
    }
}

void rime_ime::submit_direct_text(const u32string &text)
{
    commit_visible_composition();
    commit_text(text);
}

bool rime_ime::process_key_event(const easyvr::input_event_t &event, easyvr::event_type_key_t event_type)
{
    auto key = easyvr::parse_keyboard_key(event.key);
    bool consumed = engine.process_key(event);
    bool committed = submit_commit();
    bool pressed = event_type == easyvr::event_type_key_t::key_down;
    bool plain_text = ((!event.ctrl && !event.alt) && !event.meta) && (!event.text.empty() || (key == easyvr::keyboard_key_t::space));

    if(((!consumed && !committed) && pressed) && plain_text)
    {
        submit_direct_text(event.text.empty() ? U" " : event.text);
        committed = true;
    }

    refresh_context();
    return consumed || committed;
}

void rime_ime::reset_input(bool release_forwarded)
{
    bool use_ascii = engine.get_ascii_mode();
    auto key_state_table = move(key_state_map);
    key_state_map.clear();
    exception_ptr error;

    for(auto &[key, key_state] : key_state_table)
    {
        auto event = key_state.event;
        event.event_type = easyvr::get_event_type_key(easyvr::event_type_key_t::key_up);
        event.text.clear();
        event.shift = false;
        event.ctrl = false;
        event.alt = false;
        event.meta = false;
        event.handled = false;

        try
        {
            if(key_state.passed_to_rime)
            {
                engine.process_key(event);
            }

            if(release_forwarded && !key_state.consumed)
            {
                send_event(event);
            }
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }
    }

    try
    {
        engine.clear_composition();
        engine.get_commit();
        engine.set_ascii_mode(use_ascii);
        refresh_context();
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

void rime_ime::select_candidate(size_t index)
{
    if(!get_state().active || get_draining())
    {
        return;
    }

    if(engine.select_candidate(index))
    {
        submit_commit();
        refresh_context();
    }
}

void rime_ime::change_page(bool backward)
{
    if(!get_state().active || get_draining())
    {
        return;
    }

    if(engine.change_page(backward))
    {
        refresh_context();
    }
}

void rime_ime::change_ascii_mode(bool value)
{
    if(!get_state().active || get_draining())
    {
        return;
    }

    commit_visible_composition();
    engine.set_ascii_mode(value);
    refresh_context();
}

void rime_ime::process_state(easyvr::input_ui_state_t &input_state)
{
    if(input_state.active)
    {
        refresh_context();
    }
    else
    {
        reset_input(false);
    }

    panel->set_input_state(input_state);
}

void rime_ime::process_input(easyvr::input_event_t &event)
{
    if(!get_state().active || get_draining())
    {
        event.handled = true;
        return;
    }

    auto event_type = easyvr::parse_event_type_key(event.event_type);
    auto found = key_state_map.find(event.key);

    if(event_type == easyvr::event_type_key_t::key_up)
    {
        if(event.key.empty())
        {
            event.handled = true;
            return;
        }

        if(found == key_state_map.end())
        {
            return;
        }

        bool consumed = found->second.consumed;

        if(found->second.passed_to_rime)
        {
            process_key_event(event, easyvr::event_type_key_t::key_up);
        }

        key_state_map.erase(found);
        event.handled = consumed;
        return;
    }

    if(event_type != easyvr::event_type_key_t::key_down)
    {
        return;
    }

    if(found != key_state_map.end())
    {
        if(found->second.passed_to_rime && found->second.consumed)
        {
            process_key_event(event, easyvr::event_type_key_t::key_down);
        }

        event.handled = found->second.consumed;
        return;
    }

    auto key = easyvr::parse_keyboard_key(event.key);
    bool control_key = ((key == easyvr::keyboard_key_t::control) || (key == easyvr::keyboard_key_t::left_control)) || (key == easyvr::keyboard_key_t::right_control);
    bool shift_key = ((key == easyvr::keyboard_key_t::shift) || (key == easyvr::keyboard_key_t::left_shift)) || (key == easyvr::keyboard_key_t::right_shift);
    bool alt_key = ((key == easyvr::keyboard_key_t::alt) || (key == easyvr::keyboard_key_t::left_alt)) || (key == easyvr::keyboard_key_t::right_alt);
    bool meta_key = ((key == easyvr::keyboard_key_t::meta) || (key == easyvr::keyboard_key_t::left_meta)) || (key == easyvr::keyboard_key_t::right_meta);
    bool modifier_key = ((control_key || shift_key) || alt_key) || meta_key;
    bool can_process = ((!event.ctrl && !event.alt) && !event.meta) || modifier_key;

    if(event.key.empty())
    {
        event.handled = true;

        if(can_process && !event.text.empty())
        {
            submit_direct_text(event.text);
            refresh_context();
        }

        return;
    }

    bool passed_to_rime = event.text.size() <= 1u;
    bool consumed = passed_to_rime && process_key_event(event, easyvr::event_type_key_t::key_down);

    if((can_process && !passed_to_rime) && !event.text.empty())
    {
        submit_direct_text(event.text);
        refresh_context();
        consumed = true;
    }

    key_state_map.emplace(event.key, key_state_t{event, consumed, passed_to_rime});
    event.handled = consumed;
}

void rime_ime::process_drain()
{
    exception_ptr error;

    try
    {
        commit_visible_composition();
    }
    catch(...)
    {
        error = current_exception();
    }

    try
    {
        reset_input(true);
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
        panel->set_input_state(easyvr::input_ui_state_t{});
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

rime_ime::rime_ime(const filesystem::path &resource_directory, const filesystem::path &user_directory, const string &schema_id, candidate_window_configuration_t configuration) : engine(resource_directory, user_directory, schema_id), panel(make_shared<candidate_window>(move(configuration)))
{
    panel->set_action_handler([this](size_t index)
    {
        select_candidate(index);
    },

    [this](bool backward)
    {
        change_page(backward);
    },

    [this](bool value)
    {
        change_ascii_mode(value);
    });
}

rime_ime::~rime_ime()
{
    panel->set_action_handler({}, {}, {});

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