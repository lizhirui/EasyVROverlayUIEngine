#include "application.h"
#include "core/ui_runtime.h"
#include "client/connection.h"
#include <exception>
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

    void set_session_name(const std::u32string &session_name)
    {
        ui_runtime::get_current().set_session_name(session_name);
    }

    void run(const std::u32string &session_name)
    {
        auto &runtime = ui_runtime::get_current();
        runtime.set_session_name(session_name);

        if(!runtime.get_has_window())
        {
            return;
        }

        try
        {
            for(;;)
            {
                while(runtime.get_has_window() && !runtime.stopped)
                {
                    pump();

                    if(runtime.get_has_window() && !runtime.stopped)
                    {
                        runtime.wait_for_activity();
                    }
                }

                runtime.finish_run();

                if(!runtime.get_has_window() || runtime.stopped)
                {
                    return;
                }
            }
        }
        catch(...)
        {
            auto failure = std::current_exception();

            try
            {
                runtime.finish_run();
            }
            catch(...)
            {
            }

            runtime.get_connection().close();
            std::rethrow_exception(failure);
        }
    }
}