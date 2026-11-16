#include "demo_scene.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

using namespace std;
using namespace easyvrui;

u32string demo_scene::get_window_title() const
{
    u32string title = U"Translator ";

    if(counter < TWO_DIGIT_BOUNDARY)
    {
        title += U'0';
    }

    return title + convert_str_to_u32str(to_string(counter));
}

void demo_scene::window_instance_closed(event_data_t &event)
{
    uint64_t window_id = event.source.get_id();
    duplicate_count_map.erase(window_id);
    dialog_map.erase(window_id);
    auto screen_iterator = screen_window_map.find(window_id);

    if(screen_iterator != screen_window_map.end())
    {
        auto viewer_list = move(screen_iterator->second);
        screen_window_map.erase(screen_iterator);

        for(const auto &entry : viewer_list)
        {
            if(auto viewer = entry.lock(); viewer && !viewer->get_closed())
            {
                viewer->close();
            }
        }
    }
}

void demo_scene::remove_screen_window(uint64_t owner_id, uint64_t viewer_id)
{
    auto iterator = screen_window_map.find(owner_id);

    if(iterator == screen_window_map.end())
    {
        return;
    }

    erase_if(iterator->second, [viewer_id](const weak_ptr<screen_window> &entry)
    {
        auto viewer = entry.lock();
        return !viewer || (viewer->get_closed() || (viewer->get_id() == viewer_id));
    });

    if(iterator->second.empty())
    {
        screen_window_map.erase(iterator);
    }
}

void demo_scene::window_dialog_finished(const weak_ptr<translator_window> &, uint64_t owner_id, event_data_t &)
{
    dialog_map.erase(owner_id);
}

void demo_scene::track_window(const shared_ptr<window> &item)
{
    erase_if(window_list, [](const weak_ptr<window> &entry)
    {
        return entry.expired();
    });

    window_list.push_back(item);

    item->on_closed += [this](control_base &, event_data_t &event)
    {
        window_instance_closed(event);
    };
}

void demo_scene::button_dialog_click(const weak_ptr<translator_window> &owner)
{
    if(auto window_owner = owner.lock(); window_owner && !window_owner->get_closed())
    {
        show_configuration_dialog(window_owner);
    }
}

void demo_scene::button_duplicate_click(const weak_ptr<translator_window> &owner)
{
    if(auto window_owner = owner.lock(); window_owner && !window_owner->get_closed())
    {
        duplicate_window(*window_owner);
    }
}

void demo_scene::button_screen_viewer_click(const weak_ptr<translator_window> &owner)
{
    if(auto window_owner = owner.lock(); window_owner && !window_owner->get_closed())
    {
        show_screen_window(window_owner);
    }
}

demo_scene::~demo_scene()
{
    for(auto &entry : window_list)
    {
        if(auto item = entry.lock())
        {
            item->on_closed.clear();
            item->on_dialog_finished.clear();

            if(auto translator = dynamic_pointer_cast<translator_window>(item))
            {
                auto &control_list = translator->get_control_list();

                if(control_list.contains(U"button_dialog"))
                {
                    control_list[U"button_dialog"].on_click.clear();
                }

                if(control_list.contains(U"button_duplicate"))
                {
                    control_list[U"button_duplicate"].on_click.clear();
                }

                translator->get_screen_viewer_button().on_click.clear();

                if(auto bar = translator->get_menu())
                {
                    auto &file = dynamic_cast<easyvrui::menuitem &>(bar->get_control_list()[U"menuitem_file"]).get_control_list();
                    file[U"menuitem_new"].on_click.clear();
                    file[U"menuitem_settings"].on_click.clear();
                    file[U"menuitem_screen"].on_click.clear();
                }
            }
        }
    }
}

shared_ptr<translator_window> demo_scene::create_window(const reference_object_t &reference, optional<vec3_t> position, optional<vec3_t> rotation, optional<startup_position_t> startup, optional<double> physical_scale, bool lock_world)
{
    counter++;
    auto window_instance = make_shared<translator_window>(U"translator");
    window_instance->set_title(get_window_title());
    window_instance->select_reference_object(reference);

    if(startup)
    {
        window_instance->set_startup_position(*startup);
    }
    else if(position && ((reference.type == reference_object_type_t::left) || (reference.type == reference_object_type_t::right)))
    {
        window_instance->set_startup_position(startup_position_t::none);
    }

    window_instance->set_position(position.value_or(vec3_t{DEFAULT_LEFT + (static_cast<double>(counter % DEFAULT_COLUMN_COUNT) * DEFAULT_HORIZONTAL_STEP), DEFAULT_TOP, DEFAULT_DEPTH}));
    window_instance->set_rotation(rotation.value_or((reference.type == reference_object_type_t::right) ? RIGHT_ROTATION : vec3_t{}));

    if(physical_scale)
    {
        window_instance->set_physical_scale(*physical_scale);
    }
    else if(reference.type == reference_object_type_t::right)
    {
        window_instance->set_physical_scale(RIGHT_PHYSICAL_SCALE);
    }

    weak_ptr<translator_window> owner = window_instance;

    window_instance->get_control_list()[U"button_dialog"].on_click += [this, owner](control_base &, event_data_t &)
    {
        button_dialog_click(owner);
    };

    window_instance->get_control_list()[U"button_duplicate"].on_click += [this, owner](control_base &, event_data_t &)
    {
        button_duplicate_click(owner);
    };

    window_instance->get_screen_viewer_button().on_click += [this, owner](control_base &, event_data_t &)
    {
        button_screen_viewer_click(owner);
    };

    auto &file = dynamic_cast<easyvrui::menuitem &>(window_instance->get_menu()->get_control_list()[U"menuitem_file"]).get_control_list();

    file[U"menuitem_new"].on_click += [this, owner](control_base &, event_data_t &)
    {
        button_duplicate_click(owner);
    };

    file[U"menuitem_settings"].on_click += [this, owner](control_base &, event_data_t &)
    {
        button_dialog_click(owner);
    };

    file[U"menuitem_screen"].on_click += [this, owner](control_base &, event_data_t &)
    {
        button_screen_viewer_click(owner);
    };

    try
    {
        if(lock_world)
        {
            window_instance->reparent(reference_object_t{reference_object_type_t::world}, true);
            window_instance->select_reference_object(reference_object_t{reference_object_type_t::world});
        }

        track_window(window_instance);
        window_instance->show();
    }
    catch(...)
    {
        window_instance->dispose();
        throw;
    }

    return window_instance;
}

shared_ptr<translator_window> demo_scene::duplicate_window(translator_window &source)
{
    if(!source.get_world_transform())
    {
        return {};
    }

    uint64_t count = duplicate_count_map[source.get_id()] + uint64_t{1u};
    double gap = source.get_physical_width() + DUPLICATE_GAP;
    pose_t source_pose{source.get_position(), quat_t::create_from_euler(source.get_rotation())};
    auto initial_pose = source_pose * pose_t{vec3_t{gap * static_cast<double>(count), 0.0, DUPLICATE_DEPTH}, quat_t{}};
    auto window_instance = create_window(source.get_reference_object(), initial_pose.position, initial_pose.rotation.get_euler_angle_vector(), startup_position_t::none, source.get_physical_scale(), true);
    duplicate_count_map[source.get_id()] = count;
    return window_instance;
}

shared_ptr<configuration_window> demo_scene::show_configuration_dialog(const shared_ptr<translator_window> &owner)
{
    auto iterator = dialog_map.find(owner->get_id());

    if(iterator != dialog_map.end())
    {
        if(auto existing = iterator->second.lock(); existing && !existing->get_closed())
        {
            return existing;
        }
    }

    auto window_dialog = make_shared<configuration_window>(U"configuration");
    pose_t owner_pose{owner->get_position(), quat_t::create_from_euler(owner->get_rotation())};
    auto initial_pose = owner_pose * pose_t{DIALOG_POSITION, quat_t{}};
    window_dialog->set_startup_position(startup_position_t::none);
    window_dialog->set_reference_object(owner->get_reference_object());
    window_dialog->set_position(initial_pose.position);
    window_dialog->set_rotation(initial_pose.rotation.get_euler_angle_vector());
    window_dialog->set_physical_scale(owner->get_physical_scale());
    dialog_map[owner->get_id()] = window_dialog;
    weak_ptr<translator_window> weak_owner = owner;
    uint64_t owner_id = owner->get_id();

    window_dialog->on_dialog_finished += [this, weak_owner, owner_id](control_base &, event_data_t &event)
    {
        window_dialog_finished(weak_owner, owner_id, event);
    };

    track_window(window_dialog);

    try
    {
        window_dialog->show_dialog(*owner);
    }
    catch(...)
    {
        dialog_map.erase(owner->get_id());
        window_dialog->dispose();
        throw;
    }

    return window_dialog;
}

shared_ptr<screen_window> demo_scene::show_screen_window(const shared_ptr<translator_window> &owner)
{
    screen_window_count++;
    u32string number = convert_str_to_u32str(to_string(screen_window_count));

    if(screen_window_count < TWO_DIGIT_BOUNDARY)
    {
        number = U"0" + number;
    }

    auto viewer = make_shared<screen_window>(U"screen_window_" + number);
    uint64_t owner_id = owner->get_id();
    uint64_t viewer_id = viewer->get_id();

    try
    {
        viewer->set_title(U"Screen viewer " + number);
        auto owner_pose = owner->get_world_transform();
        viewer->set_physical_scale(owner->get_physical_scale());
        viewer->set_reference_object(reference_object_t{reference_object_type_t::world});

        if(owner_pose)
        {
            pose_t source_pose{owner->get_position(), quat_t::create_from_euler(owner->get_rotation())};
            auto initial_pose = source_pose * pose_t{SCREEN_WINDOW_POSITION, quat_t{}};
            viewer->set_startup_position(startup_position_t::none);
            viewer->set_reference_object(owner->get_reference_object());
            viewer->set_position(initial_pose.position);
            viewer->set_rotation(initial_pose.rotation.get_euler_angle_vector());
            viewer->reparent(reference_object_t{reference_object_type_t::world}, true);
        }
        else
        {
            viewer->set_startup_position(startup_position_t::center);
        }

        remove_screen_window(owner_id, viewer_id);
        screen_window_map[owner_id].push_back(viewer);

        viewer->on_closed += [this, owner_id, viewer_id](control_base &, event_data_t &)
        {
            remove_screen_window(owner_id, viewer_id);
        };

        track_window(viewer);
        viewer->show();
        viewer->activate();
    }
    catch(...)
    {
        remove_screen_window(owner_id, viewer_id);
        viewer->dispose();
        throw;
    }

    return viewer;
}

void demo_scene::set_up_scene()
{
    create_window(reference_object_t{reference_object_type_t::world}, vec3_t{});
    create_window(reference_object_t{reference_object_type_t::right}, RIGHT_POSITION, RIGHT_ROTATION, startup_position_t::none, RIGHT_PHYSICAL_SCALE);
}