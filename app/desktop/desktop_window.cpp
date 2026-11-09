#include "desktop_window.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/reference_object.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/geometry/pose.h"
#include "easyvr/geometry/quat.h"
#include "easyvr/geometry/vec3.h"
#include <string>

using namespace std;

void desktop_window::desktop_window_shown(easyvr::control_base &, easyvr::event_data_t &)
{
    auto &runtime = get_runtime();
    auto head = runtime.frame_map.find(easyvr::get_reference_object_type_name(easyvr::reference_object_type_t::head));
    auto reference = runtime.get_reference(*this);

    if(((head == runtime.frame_map.end()) || !head->second) || !reference)
    {
        return;
    }

    double width = get_physical_scale();
    double height = get_physical_height();
    easyvr::pose_t offset{easyvr::vec3_t{-width * 0.5, height * 0.5, -WINDOW_DISTANCE}, easyvr::quat_t{}};
    auto local = reference->get_inverse() * ((*head->second) * offset);
    set_position(local.position);
    set_rotation(local.rotation.get_euler_angle_vector());
}

desktop_window::desktop_window(const u32string &name) : window(name)
{
    set_title(U"Desktop");
    set_size(WINDOW_WIDTH, WINDOW_HEIGHT);
    set_physical_scale(WINDOW_PHYSICAL_WIDTH);

    on_shown += [this](easyvr::control_base &source, easyvr::event_data_t &event)
    {
        desktop_window_shown(source, event);
    };
}