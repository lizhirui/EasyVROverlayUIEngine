#include "screen_application.h"
#include "application_support.h"
#include "driver/messagebox.h"
#include "screen_layout.h"
#include "screen_toolbar_window.h"
#include "screen_window.h"
#include <algorithm>
#include <cmath>
#include <exception>
#include <numbers>
#include <string_view>
#include <utility>

using namespace easyvrui;
using namespace std;

filesystem::path screen_application::resolve_configuration_path(const filesystem::path &path)
{
    if(!path.empty())
    {
        return filesystem::absolute(path);
    }

    auto directory = screen_support::get_local_app_data_directory();
    return directory.is_absolute() ? (directory / "easyvrui/easyvrscreen/config.json") : filesystem::path{};
}

double screen_application::get_curvature_limit(double width)
{
    return nextafter(nextafter(2.0 * numbers::pi, 0.0) / width, 0.0);
}

void screen_application::apply_window_pose(screen_window &item, const screen_window_pose_t &pose)
{
    item.set_layout_curvature(0.0);
    item.set_physical_scale(pose.physical_scale);
    item.set_position(pose.position);
    item.set_rotation(pose.rotation);
    item.set_layout_curvature(clamp(pose.curvature, 0.0, get_curvature_limit(item.get_physical_width())));
}

void screen_application::apply_input_setting(screen_window &item, const screen_input_setting_t &setting)
{
    auto &control = item.get_screen_control();
    control.set_accept_pointer(setting.accept_pointer);
    control.set_accept_keyboard(setting.accept_keyboard);
    control.set_enable_virtual_keyboard(setting.enable_virtual_keyboard);
    control.set_enable_ime(setting.enable_ime);
}

bool screen_application::match_display(const display_monitor_t &left, const display_monitor_t &right)
{
    return (((left.screen_id == right.screen_id) && (left.monitor_key == right.monitor_key)) && ((left.left == right.left) && (left.top == right.top))) && (((left.width == right.width) && (left.height == right.height)) && ((left.primary == right.primary) && (left.display_name == right.display_name)));
}

screen_application::screen_application(const filesystem::path &config_path) : configuration_path(resolve_configuration_path(config_path)), configuration(configuration_path)
{
}

void screen_application::show_error(const u32string &message, screen_window *owner)
{
    if(!owner && target)
    {
        owner = target.get();
    }

    auto title = language.get_text(U"error_title");

    if(owner && owner->get_visible())
    {
        show_messagebox(message, title, messagebox_icon_t::error, *owner);
    }
    else
    {
        show_native_messagebox(screen_support::convert_u32str_to_str(message));
    }
}

void screen_application::configure_toolbar()
{
    toolbar = make_shared<screen_toolbar_window>(U"screen_toolbar", configuration.get_input_setting());
    toolbar->set_title(language.get_text(U"title"));
    toolbar->set_icon(icon);
    toolbar->checkbox_pointer->set_text(language.get_text(U"pointer"));
    toolbar->checkbox_keyboard->set_text(language.get_text(U"keyboard"));
    toolbar->checkbox_virtual_keyboard->set_text(language.get_text(U"virtual_keyboard"));
    toolbar->checkbox_ime->set_text(language.get_text(U"ime"));
    toolbar->button_reset_default->set_text(language.get_text(U"restore_default"));
    toolbar->set_exit_caption(language.get_text(U"exit"));
    toolbar->set_rate_caption(language.get_text(U"capture_fps"), language.get_text(U"render_fps"));
    toolbar->set_pin_caption(language.get_text(U"pin_toolbar"), language.get_text(U"unpin_toolbar"));
    toolbar->set_pinned(configuration.get_toolbar_pinned());
    toolbar->refresh_layout();

    toolbar->save_pin = [this](bool value)
    {
        configuration.set_toolbar_pinned(value);
        schedule_save();

        if(!value)
        {
            select_window(get_fallback_window());
        }
    };

    toolbar->save_input = [this](const screen_input_setting_t &setting)
    {
        configuration.set_input_setting(setting);

        for(const auto &[key, item] : window_map)
        {
            if(!item->get_closed())
            {
                apply_input_setting(*item, setting);
            }
        }

        schedule_save();
    };

    toolbar->reset_target = [this](screen_window &item)
    {
        auto selected = ranges::find_if(window_map, [&item](const auto &entry)
        {
            return entry.second.get() == &item;
        });

        if(selected != window_map.end())
        {
            reset_window(item, selected->first);
        }
    };

    toolbar->request_exit = [this]()
    {
        exit_requested = true;
    };

    toolbar->on_closed.add([this](control_base &, const event_args_t &)
    {
        exit_requested = true;
    });

    toolbar->show_hidden();
}

void screen_application::bind_window(const shared_ptr<screen_window> &item)
{
    item->set_icon(icon);
    weak_ptr<screen_window> weak = item;

    item->select_target = [this, weak](screen_window &)
    {
        if(auto selected = weak.lock(); selected && !selected->get_closed())
        {
            select_window(selected);
        }
    };

    item->save_transform = [this](screen_window &source)
    {
        auto selected = ranges::find_if(window_map, [&source](const auto &entry)
        {
            return entry.second.get() == &source;
        });

        if(selected != window_map.end())
        {
            configuration.set_monitor_pose(selected->first, source.get_position(), source.get_rotation(), source.get_physical_scale(), source.get_curvature());
            schedule_save();
        }

        if(target.get() == &source)
        {
            position_toolbar(true);
        }
    };

    item->refresh_rate = [this](screen_window &source)
    {
        if(target.get() == &source)
        {
            toolbar->refresh_rate();
        }
    };

    item->on_render_failed.add([this](control_base &source, const render_error_event_args_t &event)
    {
        show_error(screen_support::convert_str_to_u32str(event.message), &static_cast<screen_window &>(source));
    });
}

shared_ptr<screen_window> screen_application::get_fallback_window() const
{
    if(auto item = last_window.lock(); item && !item->get_closed())
    {
        return item;
    }

    auto available = ranges::find_if(window_map, [](const auto &entry)
    {
        return !entry.second->get_closed();
    });

    return (available == window_map.end()) ? nullptr : available->second;
}

void screen_application::select_window(const shared_ptr<screen_window> &item)
{
    if(item)
    {
        if(item->get_closed())
        {
            return;
        }

        last_window = item;

        if((configuration.get_toolbar_pinned() && target) && !target->get_closed())
        {
            return;
        }
    }

    if(target == item)
    {
        return;
    }

    target = item;
    toolbar->set_target(item);
    position_toolbar(true);
}

bool screen_application::update_layout_origin()
{
    static constexpr double HEAD_PROBE_DISTANCE = 1.0;
    auto position = toolbar->get_position();
    auto rotation = toolbar->get_rotation();

    if(!toolbar->center_at_view(HEAD_PROBE_DISTANCE))
    {
        return false;
    }

    auto head_rotation = quat_t::create_from_euler(toolbar->get_rotation());
    auto offset = head_rotation.rotate({toolbar->get_physical_width() * -0.5, toolbar->get_physical_height() * 0.5, -HEAD_PROBE_DISTANCE});
    layout_origin = {toolbar->get_position() - offset, head_rotation};
    layout_anchored = true;
    toolbar->set_position(position);
    toolbar->set_rotation(rotation);
    return true;
}

void screen_application::anchor_layout()
{
    if((layout_anchored || window_map.empty()) || !update_layout_origin())
    {
        return;
    }

    auto pose_map = screen_layout::get_default_pose_map(monitor_list);

    for(const auto &[key, item] : window_map)
    {
        if(!item->get_closed() && !configuration.get_monitor_setting(key).has_pose)
        {
            apply_window_pose(*item, get_anchored_pose(pose_map.at(key)));
        }
    }

    position_toolbar(true);
}

screen_window_pose_t screen_application::get_anchored_pose(const screen_window_pose_t &pose) const
{
    auto orientation = layout_origin.rotation * quat_t::create_from_euler(pose.rotation);
    return {layout_origin.transform_point(pose.position), orientation.get_euler_angle_vector(), pose.physical_scale, pose.curvature};
}

void screen_application::position_toolbar(bool refresh_density)
{
    if(target && target->get_closed())
    {
        target = get_fallback_window();
        last_window = target;
        toolbar->set_target(target);
        refresh_density = true;
    }

    if(!target)
    {
        toolbar->set_visible(false);
        return;
    }

    double width = target->get_physical_width();
    double height = target->get_physical_height();
    double screen_scale = target->get_physical_scale();

    if(refresh_density)
    {
        toolbar->update_density(width, target->get_absolute_rectangle().width);
    }

    double toolbar_scale = (width * render_style::LOGICAL_PIXELS_PER_METER) / static_cast<double>(toolbar->get_rect().width);
    auto screen_height = static_cast<uint64_t>(round((height * render_style::LOGICAL_PIXELS_PER_METER) / screen_scale));
    auto orientation = quat_t::create_from_euler(target->get_rotation());
    auto center = target->get_position() + orientation.rotate({width * 0.5, height * -0.5, 0.0});
    auto pose = screen_layout::get_toolbar_pose(center, target->get_rotation(), screen_scale, screen_height, toolbar->get_rect().height, toolbar_scale);

    auto get_occlusion = [this](const vec3_t &destination)
    {
        double fraction = 1.0;

        for(const auto &[key, item] : window_map)
        {
            if((item != target) && (!item->get_closed() && item->get_visible()))
            {
                auto rotation = quat_t::create_from_euler(item->get_rotation());
                double item_width = item->get_physical_width();
                double item_height = item->get_physical_height();
                auto item_center = item->get_position() + rotation.rotate({item_width * 0.5, item_height * -0.5, 0.0});
                auto hit = screen_layout::get_surface_hit_fraction({item_center, rotation}, item_width, item_height, item->get_curvature(), layout_origin.position, destination);

                if(hit)
                {
                    fraction = min(fraction, *hit);
                }
            }
        }

        return fraction;
    };

    double obstruction = get_occlusion(pose.position);

    if(obstruction < 1.0)
    {
        auto below = center - (pose.position - center);

        if(get_occlusion(below) == 1.0)
        {
            pose.position = below;
        }
        else
        {
            static constexpr double OCCLUSION_CLEARANCE = 0.025;
            auto ray = pose.position - layout_origin.position;
            pose.position = layout_origin.position + (ray * max(0.0, obstruction - (OCCLUSION_CLEARANCE / ray.get_length())));
        }
    }

    if(toolbar->get_physical_scale() != toolbar_scale)
    {
        toolbar->set_curvature(0.0);
        toolbar->set_physical_scale(toolbar_scale);
    }

    toolbar->set_curvature(min(target->get_curvature(), get_curvature_limit(toolbar->get_physical_width())));
    auto anchor = pose.position + pose.rotation.rotate({toolbar->get_physical_width() * -0.5, toolbar->get_physical_height() * 0.5, 0.0});
    toolbar->set_position(anchor);
    toolbar->set_rotation(target->get_rotation());
    toolbar->set_visible(true);
}

void screen_application::sync_display(vector<display_monitor_t> candidate_list)
{
    static constexpr u32string_view DEVICE_NAME_PREFIX = U"\\\\.\\DISPLAY";

    for(auto &display : candidate_list)
    {
        if(display.monitor_key.starts_with(DEVICE_NAME_PREFIX))
        {
            auto device_prefix = display.monitor_key + U":";
            auto resolution = to_string(display.width) + ("x" + to_string(display.height));
            display.monitor_key = device_prefix + screen_support::convert_str_to_u32str(resolution);

            if(!window_map.contains(display.monitor_key))
            {
                auto previous = ranges::find_if(monitor_list, [&device_prefix](const display_monitor_t &item)
                {
                    return item.monitor_key.starts_with(device_prefix);
                });

                if(previous != monitor_list.end())
                {
                    auto entry = window_map.extract(previous->monitor_key);

                    if(!entry.empty())
                    {
                        entry.key() = display.monitor_key;
                        window_map.insert(move(entry));
                    }
                }
            }
        }
    }

    if(ranges::equal(candidate_list, monitor_list, match_display))
    {
        return;
    }

    auto pose_map = screen_layout::get_default_pose_map(candidate_list);

    if(!layout_anchored && !pose_map.empty())
    {
        update_layout_origin();
    }

    if(target && (ranges::none_of(window_map, [&](const auto &entry)
    {
        return (entry.second == target) && pose_map.contains(entry.first);

    })))
    {
        select_window({});
    }

    for(auto iterator = window_map.begin();iterator != window_map.end();)
    {
        if(!pose_map.contains(iterator->first))
        {
            iterator->second->close(true);
            iterator = window_map.erase(iterator);
        }
        else
        {
            iterator++;
        }
    }

    for(const auto &display : candidate_list)
    {
        auto pose = pose_map.find(display.monitor_key);

        if(pose == pose_map.end())
        {
            continue;
        }

        auto existing = window_map.find(display.monitor_key);
        bool added = existing == window_map.end();
        auto item = added ? make_shared<screen_window>(U"screen") : existing->second;

        if(item->get_closed())
        {
            continue;
        }

        bool resized = (item->get_display_width() != display.width) || (item->get_display_height() != display.height);
        auto setting = configuration.get_monitor_setting(display.monitor_key);
        double previous_width = item->get_physical_width();
        double previous_height = item->get_physical_height();
        double previous_curvature = item->get_curvature();

        if(resized)
        {
            item->set_layout_curvature(0.0);
        }

        auto size = screen_layout::get_window_size(display.width, display.height);
        item->set_title(language.get_text(U"title") + (U" · " + display.display_name));
        item->bind_display(display.screen_id, display.width, display.height, size.width, size.height);

        if(!added && resized)
        {
            auto rectangle = item->get_absolute_rectangle();
            double scale = (previous_width / static_cast<double>(rectangle.width)) * render_style::LOGICAL_PIXELS_PER_METER;
            double next_height = (static_cast<double>(rectangle.height) / static_cast<double>(rectangle.width)) * previous_width;
            auto orientation = quat_t::create_from_euler(item->get_rotation());
            auto position = item->get_position() + orientation.rotate({0.0, (next_height - previous_height) * 0.5, 0.0});
            apply_window_pose(*item, {position, item->get_rotation(), scale, previous_curvature});
            configuration.set_monitor_pose(display.monitor_key, item->get_position(), item->get_rotation(), item->get_physical_scale(), item->get_curvature());
            schedule_save();
        }
        else if(!setting.has_pose)
        {
            apply_window_pose(*item, get_anchored_pose(pose->second));
        }
        else if(added)
        {
            try
            {
                apply_window_pose(*item, {setting.position, setting.rotation, setting.physical_scale, setting.curvature});
            }
            catch(const exception &error)
            {
                apply_window_pose(*item, get_anchored_pose(pose->second));
                configuration.reset_monitor_pose(display.monitor_key);
                schedule_save();
                pending_configuration_error += ((display.display_name + U"\n") + get_user_error_message(error)) + U"\n";
            }
        }

        if(added)
        {
            apply_input_setting(*item, configuration.get_input_setting());
            bind_window(item);
            item->show();
            window_map.emplace(display.monitor_key, item);
        }
    }

    monitor_list = move(candidate_list);

    if(!target && !window_map.empty())
    {
        auto primary = ranges::find_if(monitor_list, [](const display_monitor_t &item)
        {
            return item.primary;
        });

        auto selected = (primary == monitor_list.end()) ? window_map.end() : window_map.find(primary->monitor_key);
        select_window(((selected != window_map.end()) && !selected->second->get_closed()) ? selected->second : get_fallback_window());
    }

    toolbar->refresh_target();
    position_toolbar(true);
}

void screen_application::poll_display(chrono::steady_clock::time_point now)
{
    if(display_query.valid() && (display_query.wait_for(chrono::seconds{0}) == future_status::ready))
    {
        try
        {
            sync_display(display_query.get());
            display_error_reported = false;

            if(!pending_configuration_error.empty())
            {
                show_error(exchange(pending_configuration_error, {}));
            }
        }
        catch(const exception &error)
        {
            if(!display_error_reported)
            {
                display_error_reported = true;
                show_error(screen_support::convert_str_to_u32str(get_error_message(error)));
            }
        }
    }

    if(!display_query.valid() && (now >= poll_after))
    {
        display_query = async(launch::async, &display_monitor::get_monitor_list);
        poll_after = now + DISPLAY_POLL_INTERVAL;
    }
}

void screen_application::schedule_save()
{
    save_after = chrono::steady_clock::now() + SAVE_DELAY;
}

void screen_application::save_configuration()
{
    if(configuration.save())
    {
        save_after.reset();
        save_error_reported = false;
    }
    else
    {
        save_after = chrono::steady_clock::now() + DISPLAY_POLL_INTERVAL;

        if(!save_error_reported)
        {
            save_error_reported = true;
            const error_diagnostic DIAGNOSTIC(source_location::current(), "configuration.save()");
            show_native_messagebox(DIAGNOSTIC.get_message("operation_failed", "EasyVRScreen configuration could not be saved"));
        }
    }
}

void screen_application::reset_window(screen_window &item, const u32string &key)
{
    update_layout_origin();
    auto pose_map = screen_layout::get_default_pose_map(monitor_list);
    auto size = screen_layout::get_window_size(item.get_display_width(), item.get_display_height());
    item.set_layout_curvature(0.0);
    item.set_size(size.width, size.height);
    apply_window_pose(item, get_anchored_pose(pose_map.at(key)));
    configuration.reset_monitor_pose(key);
    save_configuration();
    position_toolbar(true);
}

void screen_application::run()
{
    auto manifest = read_application_entry(get_application_directory() / "easyvrscreen.easyvrui");

    if(!manifest.icon_data.empty())
    {
        icon = drawing_image::load_memory(manifest.icon_data);
    }
    else if(!manifest.icon_path.empty())
    {
        icon = drawing_image::load_file(manifest.icon_path);
    }

    bool load_failed = configuration_path.empty() || (filesystem::exists(configuration_path) && !configuration.load());
    configure_toolbar();

    for(const auto &key : configuration.get_invalid_monitor_key_list())
    {
        const error_diagnostic DIAGNOSTIC(source_location::current(), "saved monitor pose is valid");
        pending_configuration_error += (screen_support::convert_str_to_u32str(DIAGNOSTIC.get_message("operation_failed")) + (U"\n" + key)) + U"\n";
    }

    if(load_failed)
    {
        const error_diagnostic DIAGNOSTIC(source_location::current(), "configuration.load()");
        pending_configuration_error += screen_support::convert_str_to_u32str(DIAGNOSTIC.get_message("operation_failed", "EasyVRScreen configuration could not be loaded"));
    }

    while(!exit_requested && pump(PUMP_TIMEOUT_MILLISECOND))
    {
        if(exit_requested)
        {
            break;
        }

        auto now = chrono::steady_clock::now();
        anchor_layout();
        poll_display(now);
        position_toolbar();
        toolbar->update_hover(now);

        for(const auto &[key, item] : window_map)
        {
            if(!item->get_closed() && item->check_capture_failure(now))
            {
                show_error(language.get_text(U"error_message"), item.get());
            }
        }

        if(save_after && (now >= *save_after))
        {
            save_configuration();
        }
    }

    if(save_after)
    {
        save_configuration();
    }

    for(const auto &[key, item] : window_map)
    {
        item->close(true);
    }

    if(!toolbar->get_closed())
    {
        toolbar->close(true);
    }
}