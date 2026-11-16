#include "file_manager_window.h"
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
        easyvrui::set_application_name(U"file_manager");
        auto manager = make_shared<file_manager_window>(U"file_manager");
        manager->show();
        static constexpr uint64_t PUMP_TIMEOUT_MILLISECOND = 16u;

        while(easyvrui::pump(PUMP_TIMEOUT_MILLISECOND))
        {
            manager->poll_shell_result();
        }

        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}