#include "task_manager_window.h"
#include "easyvr/application.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/core/ui_runtime.h"
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>

using namespace std;

int32_t main()
{
    try
    {
        easyvr::set_session_name(U"task_manager");
        auto item = make_shared<task_manager_window>(U"task_manager");
        item->show();
        item->refresh_snapshot();
        auto &runtime = easyvr::ui_runtime::get_current();

        while(runtime.get_has_window() && !runtime.stopped)
        {
            easyvr::pump();
            item->update_initial_placement();
            item->pump_snapshot();

            if(runtime.get_has_window() && !runtime.stopped)
            {
                runtime.wait_for_activity(chrono::steady_clock::now() + chrono::milliseconds{16});
            }
        }

        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}