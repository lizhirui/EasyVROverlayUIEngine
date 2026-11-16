#include "driver/process_instance.h"
#include "english_ime.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t main()
{
    try
    {
        process_instance instance(U"easyvrui_english");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvrui::set_application_name(U"easyvrui_english");
        english_ime ime;
        ime.register_provider(easyvrui::input_role_t::ime, true, U"EasyVRUI English", U"en");
        ime.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}