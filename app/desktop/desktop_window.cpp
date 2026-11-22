#include "desktop_window.h"
#include "application_support.h"
#include "desktop_app_tile.h"
#include "driver/desktop_icon.h"
#include <easyvrui.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

using namespace std;
using namespace easyvrui;

u32string desktop_window::get_network_text() const
{
    if(network_state == desktop_status::network_state_t::online)
    {
        return language.get_text(desktop_text_key_t::online);
    }

    if(network_state == desktop_status::network_state_t::offline)
    {
        return language.get_text(desktop_text_key_t::offline);
    }

    return language.get_text(desktop_text_key_t::unknown);
}

void desktop_window::bind_design_control()
{
    label_heading->set_text(language.get_text(desktop_text_key_t::apps));
    button_add_app->set_text(language.get_text(desktop_text_key_t::add_app));
    button_remove_app->set_text(language.get_text(desktop_text_key_t::remove_app));
    button_refresh->set_text(language.get_text(desktop_text_key_t::refresh));

    button_add_app->on_click += [this](control_base &, event_args_t &)
    {
        select_application_to_add();
    };

    button_remove_app->on_click += [this](control_base &, event_args_t &)
    {
        set_removal_mode(!removal_mode);
    };

    button_refresh->on_click += [this](control_base &, event_args_t &event)
    {
        button_refresh_click(event);
    };
}

void desktop_window::create_app_tile(const filesystem::path &manifest_path, const application_entry_t &entry, uint64_t index)
{
    static constexpr array<uint32_t, 4u> ICON_COLOR_LIST{0x346eaaffu, 0x5a60aaffu, 0x237f76ffu, 0x9b693affu};
    uint64_t column = index % GRID_COLUMN_COUNT;
    uint64_t row = index / GRID_COLUMN_COUNT;
    uint64_t left = 20u + (column * GRID_COLUMN_PITCH);
    uint64_t top = 12u + (row * GRID_ROW_PITCH);
    u32string suffix = desktop_support::convert_str_to_u32str(to_string(index));
    bool removable = configuration.is_user_manifest(manifest_path);
    auto tile = make_shared<desktop_app_tile>(U"app_" + suffix, removable);
    tile->set_rect(rectangle_t{left, top, TILE_WIDTH, TILE_HEIGHT});
    tile->set_text(entry.name);
    tile->set_background_color(scrollpanel_app->get_background_color());
    tile->set_icon_color(ICON_COLOR_LIST[static_cast<size_t>(index % ICON_COLOR_LIST.size())]);
    tile->set_icon_source(desktop_icon::load(entry.icon_path, entry.icon_data));
    tile->set_removal_mode(removal_mode);
    scrollpanel_app->get_control_list().add(tile);

    tile->on_click += [this, manifest_path, name = entry.name, removable](control_base &, event_args_t &)
    {
        if(get_closed())
        {
            return;
        }

        if(!removal_mode)
        {
            launch_manifest(manifest_path, name);
        }
        else if(removable)
        {
            remove_user_application(manifest_path);
        }
    };
}

void desktop_window::reload_application_list()
{
    configuration.reload();

    for(control *item : scrollpanel_app->get_control_list().get_item_list())
    {
        item->on_click.clear();
    }

    scrollpanel_app->get_control_list().clear();
    uint64_t index = 0u;
    u32string failure_text;

    for(const filesystem::path &manifest_path : configuration.get_manifest_path_list())
    {
        try
        {
            auto entry = read_application_entry(manifest_path);
            create_app_tile(manifest_path, entry, index);
            index++;
        }
        catch(const exception &error)
        {
            if(!failure_text.empty())
            {
                failure_text += U"\n";
            }

            failure_text += get_user_error_message(error);
        }
    }

    if(index == 0u)
    {
        auto empty = make_shared<label>(U"label_empty");
        empty->set_rect(rectangle_t{24u, 24u, 720u, 44u});
        empty->set_text(language.get_text(desktop_text_key_t::empty));
        scrollpanel_app->get_control_list().add(empty);
    }

    label_error->set_text(failure_text);
    label_error->set_foreground_color(COLOR_ERROR);
    label_error->set_visible(!failure_text.empty());
}

void desktop_window::launch_manifest(const filesystem::path &manifest_path, const u32string &name)
{
    try
    {
        if(auto reason = desktop_configuration::get_manifest_error(manifest_path))
        {
            show_application_error(language.get_text(*reason));
            return;
        }

        launch_application(manifest_path);
        label_error->set_visible(false);
    }
    catch(const exception &error)
    {
        show_application_error(((name + U": ") + language.get_text(desktop_text_key_t::failed)) + get_user_error_message(error));
    }
}

void desktop_window::button_refresh_click(event_args_t &)
{
    try
    {
        reload_application_list();
    }
    catch(const exception &error)
    {
        show_application_error(get_user_error_message(error));
    }
}

void desktop_window::set_removal_mode(bool value)
{
    if(removal_mode == value)
    {
        return;
    }

    removal_mode = value;
    button_remove_app->set_text(language.get_text(value ? desktop_text_key_t::done : desktop_text_key_t::remove_app));

    for(control *item : scrollpanel_app->get_control_list().get_item_list())
    {
        if(auto *tile = dynamic_cast<desktop_app_tile *>(item))
        {
            tile->set_removal_mode(value);
        }
    }
}

void desktop_window::remove_user_application(const filesystem::path &manifest_path)
{
    try
    {
        bool removed = configuration.remove_user_manifest(manifest_path);
        reload_application_list();

        if(!removed)
        {
            show_application_error(language.get_text(desktop_text_key_t::application_rejected));
        }
    }
    catch(const exception &error)
    {
        show_application_error(get_user_error_message(error));
    }
}

void desktop_window::select_application_to_add()
{
    try
    {
        set_removal_mode(false);
        auto dialog_title = language.get_text(desktop_text_key_t::add_app);
        auto path_list = file_open_dialog(dialog_title, {}, {}, {{U"EasyVRUI", {U"*.easyvrui"}}}, 0u, false, dialog_title, this);

        if(path_list.empty())
        {
            return;
        }

        auto reason = desktop_text_key_t::application_rejected;

        if(configuration.add_user_manifest(path_list.front(), &reason))
        {
            reload_application_list();
        }
        else
        {
            show_application_error(language.get_text(reason));
        }
    }
    catch(const exception &error)
    {
        show_application_error(get_user_error_message(error));
    }
}

void desktop_window::show_application_error(const u32string &text)
{
    label_error->set_text(text);
    label_error->set_foreground_color(COLOR_ERROR);
    label_error->set_visible(true);
}

void desktop_window::desktop_window_shown(control_base &, event_args_t &)
{
    center_at_view(WINDOW_DISTANCE);
}

desktop_window::desktop_window(const u32string &name, desktop_configuration config) : desktop_window_ui(name), configuration(move(config))
{
    bind_design_control();
    reload_application_list();
    update_status();

    on_shown += [this](control_base &source, event_args_t &event)
    {
        desktop_window_shown(source, event);
    };

    on_closing += [this](control_base &, cancel_event_args_t &event)
    {
        hide();
        event.cancel = true;
    };

    auto exit_removal_mode = [this](control_base &, event_args_t &)
    {
        set_removal_mode(false);
    };

    on_hidden += exit_removal_mode;
    on_closed += exit_removal_mode;
}

desktop_window::~desktop_window()
{
    for(control *item : scrollpanel_app->get_control_list().get_item_list())
    {
        item->on_click.clear();
    }

    button_add_app->on_click.clear();
    button_remove_app->on_click.clear();
    button_refresh->on_click.clear();
    on_shown.clear();
    on_closing.clear();
    on_hidden.clear();
    on_closed.clear();
}

void desktop_window::update_status()
{
    if(get_closed())
    {
        return;
    }

    u32string clock_text = desktop_status::get_clock_text();

    if(label_clock->get_text() != clock_text)
    {
        label_clock->set_text(clock_text);
    }

    auto now = chrono::steady_clock::now();

    if(now >= next_network_refresh)
    {
        network_state = desktop_status::get_network_state();
        next_network_refresh = now + chrono::seconds(NETWORK_REFRESH_SECOND);
        label_network->set_text(get_network_text());
    }
}