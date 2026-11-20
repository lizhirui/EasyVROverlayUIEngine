#include "application.h"
#include "easyvrui/serialization/wire_value.h"
#include "core/ui_runtime.h"
#include "client/connection.h"
#include "serialization/protocol_key.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>

namespace easyvrui
{
    void show_input_ui(window &item, const rectangle_t &rectangle, std::function<void(bool)> completion)
    {
        std::function<void(const json &)> response;

        if(completion)
        {
            response = [completion](const json &value)
            {
                completion(value.value(get_response_key(response_key_t::ok), false));
            };
        }

        ui_runtime::get_current().show_input_ui(item, rectangle, std::move(response));
    }

    void hide_input_ui(std::function<void(bool)> completion)
    {
        std::function<void(const json &)> response;

        if(completion)
        {
            response = [completion](const json &value)
            {
                completion(value.value(get_response_key(response_key_t::ok), false));
            };
        }

        ui_runtime::get_current().hide_input_ui(std::move(response));
    }

    bool pump(uint64_t timeout_millisecond)
    {
        auto &runtime = ui_runtime::get_current();
        runtime.pump_message_list();
        runtime.tick(0.0);
        runtime.flush_window_list();

        if(!runtime.get_has_window() || runtime.stopped)
        {
            runtime.finish_run();
            return runtime.get_has_window() && !runtime.stopped;
        }

        if(timeout_millisecond != 0u)
        {
            auto now = std::chrono::steady_clock::now();
            auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::time_point::max() - now);
            auto bounded = std::min(timeout_millisecond, static_cast<uint64_t>(remaining.count()));
            runtime.wait_for_activity(now + std::chrono::milliseconds{static_cast<int64_t>(bounded)});
            runtime.pump_message_list();
            runtime.tick(0.0);
            runtime.flush_window_list();
        }

        if(!runtime.get_has_window() || runtime.stopped)
        {
            runtime.finish_run();
        }

        return runtime.get_has_window() && !runtime.stopped;
    }

    double measure_text(const std::u32string &text, const font_t &font)
    {
        return ui_runtime::get_current().measure(text, font);
    }

    void set_application_name(const std::u32string &application_name)
    {
        ui_runtime::get_current().set_session_name(application_name);
    }

    void run(const std::u32string &application_name)
    {
        auto &runtime = ui_runtime::get_current();
        runtime.set_session_name(application_name);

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