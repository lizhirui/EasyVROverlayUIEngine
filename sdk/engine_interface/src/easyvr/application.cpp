#include "application.h"
#include "core/ui_runtime.h"
#include <functional>

namespace easyvr
{
    void show_input_ui(window &item, const rectangle_t &rectangle, std::function<void(const json &)> completion)
    {
        ui_runtime::get_current().show_input_ui(item, rectangle, std::move(completion));
    }

    void hide_input_ui(std::function<void(const json &)> completion)
    {
        ui_runtime::get_current().hide_input_ui(std::move(completion));
    }

    void pump()
    {
        auto &runtime = ui_runtime::get_current();
        runtime.pump_message_list();
        runtime.tick(0.0);
        runtime.flush_window_list();
    }

    void run()
    {
        auto &runtime = ui_runtime::get_current();

        while(runtime.get_has_window() && !runtime.stopped)
        {
            pump();

            if(runtime.get_has_window() && !runtime.stopped)
            {
                runtime.wait_for_activity();
            }
        }
    }
}