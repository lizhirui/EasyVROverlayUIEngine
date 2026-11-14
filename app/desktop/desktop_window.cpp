#include "desktop_window.h"
#include "desktop_app_tile.h"
#include "driver/desktop_icon.h"
#include "easyvr/application_catalog.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/label.h"
#include "easyvr/control/reference_object.h"
#include "easyvr/control/scrollpanel.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/geometry/pose.h"
#include "easyvr/geometry/quat.h"
#include "easyvr/geometry/vec3.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

using namespace std;
using namespace easyvr;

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

void desktop_window::create_static_control()
{
    clock_label = make_shared<label>(U"clock");
    clock_label->set_rect(RECTANGLE_CLOCK);
    clock_label->set_foreground_color(COLOR_ACCENT);
    clock_label->set_font(font_t{U"Segoe UI", 20u, true, false});
    get_control_list().add(clock_label);
    network_label = make_shared<label>(U"network");
    network_label->set_rect(RECTANGLE_NETWORK);
    network_label->set_foreground_color(COLOR_MUTED);
    get_control_list().add(network_label);
    auto heading = make_shared<label>(U"heading");
    heading->set_rect(RECTANGLE_HEADING);
    heading->set_text(language.get_text(desktop_text_key_t::apps));
    heading->set_font(font_t{U"Segoe UI", 26u, true, false});
    get_control_list().add(heading);
    refresh_button = make_shared<button>(U"refresh");
    refresh_button->set_rect(RECTANGLE_REFRESH);
    refresh_button->set_text(language.get_text(desktop_text_key_t::refresh));
    get_control_list().add(refresh_button);
    app_panel = make_shared<scrollpanel>(U"app_panel");
    app_panel->set_rect(RECTANGLE_APP_PANEL);
    app_panel->set_background_color(COLOR_PANEL_BACKGROUND);
    app_panel->set_horizontal_scrollbar_visible(false);
    get_control_list().add(app_panel);
    error_label = make_shared<label>(U"error");
    error_label->set_rect(RECTANGLE_STATUS);
    error_label->set_foreground_color(COLOR_MUTED);
    error_label->set_visible(false);
    get_control_list().add(error_label);

    refresh_button->on_click += [this](control_base &, event_data_t &event)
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
    u32string suffix = convert_str_to_u32str(to_string(index));
    auto tile = make_shared<desktop_app_tile>(U"app_" + suffix);
    tile->set_rect(rectangle_t{left, top, TILE_WIDTH, TILE_HEIGHT});
    tile->set_text(entry.name);
    tile->set_background_color(COLOR_PANEL_BACKGROUND);
    tile->set_icon_color(ICON_COLOR_LIST[static_cast<size_t>(index % ICON_COLOR_LIST.size())]);
    tile->set_icon_source(desktop_icon::load(entry.icon_path, entry.icon_data));
    app_panel->add(tile);

    tile->on_click += [this, manifest_path, name = entry.name](control_base &, event_data_t &)
    {
        launch_manifest(manifest_path, name);
    };
}

void desktop_window::reload_application_list()
{
    configuration.reload();

    for(control *item : app_panel->get_child_list())
    {
        item->on_click.clear();
    }

    app_panel->clear();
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
                failure_text += U"; ";
            }

            failure_text += (manifest_path.filename().u32string() + U": ") + convert_str_to_u32str(get_error_message(error));
        }
    }

    if(index == 0u)
    {
        auto empty = make_shared<label>(U"empty");
        empty->set_rect(rectangle_t{24u, 24u, 728u, 44u});
        empty->set_text(language.get_text(desktop_text_key_t::empty));
        app_panel->add(empty);
    }

    error_label->set_text(failure_text);
    error_label->set_foreground_color(COLOR_ERROR);
    error_label->set_visible(!failure_text.empty());
}

void desktop_window::launch_manifest(const filesystem::path &manifest_path, const u32string &name)
{
    if(get_closed())
    {
        return;
    }

    try
    {
        launch_application(manifest_path);
        error_label->set_visible(false);
    }
    catch(const exception &error)
    {
        error_label->set_text(((name + U": ") + language.get_text(desktop_text_key_t::failed)) + convert_str_to_u32str(get_error_message(error)));
        error_label->set_foreground_color(COLOR_ERROR);
        error_label->set_visible(true);
    }
}

void desktop_window::button_refresh_click(event_data_t &)
{
    try
    {
        reload_application_list();
    }
    catch(const exception &error)
    {
        error_label->set_text(convert_str_to_u32str(get_error_message(error)));
        error_label->set_foreground_color(COLOR_ERROR);
        error_label->set_visible(true);
    }
}

void desktop_window::desktop_window_shown(control_base &, event_data_t &)
{
    auto &runtime = get_runtime();
    auto head = runtime.frame_map.find(get_reference_object_type_name(reference_object_type_t::head));
    auto reference = runtime.get_reference(*this);

    if(((head == runtime.frame_map.end()) || !head->second) || !reference)
    {
        return;
    }

    double width = get_physical_width();
    double height = get_physical_height();
    pose_t offset{vec3_t{-width * 0.5, height * 0.5, -WINDOW_DISTANCE}, quat_t{}};
    auto local = reference->get_inverse() * ((*head->second) * offset);
    set_position(local.position);
    set_rotation(local.rotation.get_euler_angle_vector());
}

desktop_window::desktop_window(const u32string &name) : window(name)
{
    set_title(U"EasyVR Desktop");
    set_size(WINDOW_WIDTH, WINDOW_HEIGHT);
    set_physical_scale((WINDOW_PHYSICAL_WIDTH * render_style::LOGICAL_PIXELS_PER_METER) / static_cast<double>(WINDOW_WIDTH));
    set_background_color(COLOR_DESKTOP_BACKGROUND);
    set_show_close_button(true);
    create_static_control();
    reload_application_list();
    update_status();

    on_shown += [this](control_base &source, event_data_t &event)
    {
        desktop_window_shown(source, event);
    };

    on_closing += [this](control_base &, event_data_t &event)
    {
        hide();
        event.data.insert(U"cancel", true);
    };
}

desktop_window::~desktop_window()
{
    for(control *item : app_panel->get_child_list())
    {
        item->on_click.clear();
    }

    refresh_button->on_click.clear();
    on_shown.clear();
    on_closing.clear();
}

void desktop_window::update_status()
{
    if(get_closed())
    {
        return;
    }

    u32string clock = desktop_status::get_clock_text();

    if(clock_label->get_text() != clock)
    {
        clock_label->set_text(clock);
    }

    auto now = chrono::steady_clock::now();

    if(now >= next_network_refresh)
    {
        network_state = desktop_status::get_network_state();
        next_network_refresh = now + chrono::seconds(NETWORK_REFRESH_SECOND);
        network_label->set_text(get_network_text());
    }
}