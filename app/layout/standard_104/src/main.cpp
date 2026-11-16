#include "driver/process_instance.h"
#include "virtual_keyboard.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t main()
{
    try
    {
        process_instance instance(U"standard_104");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvrui::set_application_name(U"standard_104");
        virtual_keyboard keyboard;
        keyboard.register_provider(easyvrui::input_role_t::layout, true, U"standard_104");
        keyboard.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}