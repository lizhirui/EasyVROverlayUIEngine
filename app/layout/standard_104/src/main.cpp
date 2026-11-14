#include "driver/process/process_instance.h"
#include "easyvr/application.h"
#include "easyvr/common/error_diagnostic.h"
#include "virtual_keyboard.h"
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t main()
{
    try
    {
        easyvr::process_instance instance(U"standard_104");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvr::set_session_name(U"standard_104");
        virtual_keyboard keyboard;
        keyboard.register_provider(easyvr::input_role_t::layout, true, U"standard_104");
        keyboard.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}