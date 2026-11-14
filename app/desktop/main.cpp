#include "driver/process/process_instance.h"
#include "desktop_window.h"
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
        easyvr::process_instance instance(U"desktop");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvr::set_session_name(U"desktop");
        auto desktop = make_shared<desktop_window>(U"desktop");
        desktop->show();
        desktop->hide();
        auto &runtime = easyvr::ui_runtime::get_current();

        while(runtime.get_has_window() && !runtime.stopped)
        {
            easyvr::pump();
            desktop->update_status();

            if(runtime.get_has_window() && !runtime.stopped)
            {
                runtime.wait_for_activity(chrono::steady_clock::now() + chrono::seconds(1));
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