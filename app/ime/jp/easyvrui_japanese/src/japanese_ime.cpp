#include "japanese_ime.h"
#include <cstddef>
#include <exception>
#include <filesystem>
#include <memory>
#include <utility>

using namespace std;

void japanese_ime::submit_commit()
{
    auto text = engine.get_commit();

    if(!text.empty())
    {
        commit_text(text);
    }
}

void japanese_ime::refresh_context()
{
    panel->set_context(engine.get_context(), engine.get_ascii_mode());
}

void japanese_ime::select_candidate(size_t index)
{
    if((get_state().active && !get_draining()) && engine.select_candidate(index))
    {
        submit_commit();
        refresh_context();
    }
}

void japanese_ime::change_page(bool backward)
{
    if((get_state().active && !get_draining()) && engine.change_page(backward))
    {
        refresh_context();
    }
}

void japanese_ime::change_ascii_mode(bool value)
{
    if(get_state().active && !get_draining())
    {
        engine.set_ascii_mode(value);
        submit_commit();
        refresh_context();
    }
}

void japanese_ime::process_state(easyvrui::input_ui_state_t &input_state)
{
    if(!input_state.active)
    {
        engine.clear();
    }

    refresh_context();
    panel->set_input_state(input_state);
}

void japanese_ime::process_input(easyvrui::input_event_t &event)
{
    if(!get_state().active || get_draining())
    {
        event.handled = true;
        return;
    }

    event.handled = engine.process_key(event);
    submit_commit();
    refresh_context();
}

void japanese_ime::process_drain()
{
    exception_ptr error;

    for(const auto &event : engine.release_key_state())
    {
        try
        {
            send_event(event);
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
        engine.commit_visible();
        submit_commit();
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
        engine.clear();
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
        panel->set_input_state(easyvrui::input_ui_state_t{});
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

japanese_ime::japanese_ime(const filesystem::path &resource_directory, const filesystem::path &user_directory, candidate_window_configuration_t configuration) : engine(resource_directory, user_directory), panel(make_shared<candidate_window>(move(configuration)))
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

japanese_ime::~japanese_ime()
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
        panel->close(true);
    }
    catch(...)
    {
    }
}