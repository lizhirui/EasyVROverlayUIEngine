#include "task_manager_window.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>

using namespace std;

int32_t main()
{
    try
    {
        easyvrui::set_application_name(U"task_manager");
        auto item = make_shared<task_manager_window>(U"task_manager");
        item->show();
        item->refresh_snapshot();
        static constexpr uint64_t PUMP_TIMEOUT_MILLISECOND = 16u;

        while(easyvrui::pump(PUMP_TIMEOUT_MILLISECOND))
        {
            item->pump_snapshot();
        }

        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}