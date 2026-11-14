#include "driver/process/process_instance.h"
#include "easyvr/application.h"
#include "easyvr/common/error_diagnostic.h"
#include "english_ime.h"
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t main()
{
    try
    {
        easyvr::process_instance instance(U"easyvr_english");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvr::set_session_name(U"easyvr_english");
        english_ime ime;
        ime.register_provider(easyvr::input_role_t::ime, true, U"EasyVR English", U"en");
        ime.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}