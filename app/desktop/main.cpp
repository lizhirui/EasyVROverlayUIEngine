#include "driver/process_instance.h"
#include "desktop_window.h"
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
        process_instance instance(U"desktop");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvrui::set_application_name(U"desktop");
        auto desktop = make_shared<desktop_window>(U"desktop");
        desktop->show();
        desktop->hide();
        static constexpr uint64_t PUMP_TIMEOUT_MILLISECOND = 1000u;

        while(easyvrui::pump(PUMP_TIMEOUT_MILLISECOND))
        {
            desktop->update_status();
        }

        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}