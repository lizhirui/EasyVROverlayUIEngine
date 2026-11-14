#include "file_manager_window.h"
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
        easyvr::set_session_name(U"file_manager");
        auto manager = make_shared<file_manager_window>(U"file_manager");
        manager->show();
        easyvr::ui_runtime &runtime = easyvr::ui_runtime::get_current();

        while(runtime.get_has_window() && !runtime.stopped)
        {
            easyvr::pump();
            manager->update_initial_placement();
            manager->poll_shell_result();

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