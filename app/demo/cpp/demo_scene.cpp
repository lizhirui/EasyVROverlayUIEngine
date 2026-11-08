#include "demo_scene.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/property.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

using namespace std;
using namespace easyvr;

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
    duplicate_count_map.erase(event.source.get_id());
    dialog_map.erase(event.source.get_id());
}

void demo_scene::window_dialog_finished(const weak_ptr<translator_window> &owner, uint64_t owner_id, event_data_t &event)
{
    dialog_map.erase(owner_id);

    if(auto window_owner = owner.lock(); window_owner && !window_owner->get_closed())
    {
        window_owner->set_status_text(U"Dialog result: " + event.data.get_property<u32string>(U"result"));
    }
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
            }
        }
    }
}

shared_ptr<translator_window> demo_scene::create_window(const reference_object_t &reference, optional<vec3_t> position)
{
    counter++;
    auto window_instance = make_shared<translator_window>(U"translator");
    window_instance->set_title(get_window_title());
    window_instance->select_reference_object(reference);
    window_instance->set_position(position.value_or(vec3_t{DEFAULT_LEFT + (static_cast<double>(counter % DEFAULT_COLUMN_COUNT) * DEFAULT_HORIZONTAL_STEP), DEFAULT_TOP, DEFAULT_DEPTH}));
    weak_ptr<translator_window> owner = window_instance;

    window_instance->get_control_list()[U"button_dialog"].on_click += [this, owner](control_base &, event_data_t &)
    {
        button_dialog_click(owner);
    };

    window_instance->get_control_list()[U"button_duplicate"].on_click += [this, owner](control_base &, event_data_t &)
    {
        button_duplicate_click(owner);
    };

    track_window(window_instance);
    window_instance->show();
    return window_instance;
}

shared_ptr<translator_window> demo_scene::duplicate_window(translator_window &source)
{
    if(!source.get_world_transform())
    {
        return {};
    }

    uint64_t &count = duplicate_count_map[source.get_id()];
    count++;
    double gap = source.get_physical_scale() + DUPLICATE_GAP;
    auto window_instance = create_window(reference_object_t{reference_object_type_t::window, source.get_id()}, vec3_t{gap * static_cast<double>(count), 0.0, DUPLICATE_DEPTH});
    window_instance->reparent(reference_object_t{reference_object_type_t::world, 0u}, true);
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
    window_dialog->set_reference_object(reference_object_t{reference_object_type_t::window, owner->get_id()});
    window_dialog->set_position(DIALOG_POSITION);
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

void demo_scene::set_up_scene()
{
    create_window(reference_object_t{reference_object_type_t::world, 0u}, vec3_t{});
    auto window_right = create_window(reference_object_t{reference_object_type_t::right, 0u}, RIGHT_POSITION);
    window_right->set_rotation(RIGHT_ROTATION);
    window_right->set_physical_scale(RIGHT_PHYSICAL_SCALE);
}