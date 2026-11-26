#include "driver/process_instance.h"
#include "japanese_ime.h"
#include "application_environment.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t main()
{
    try
    {
        auto user_directory = get_user_data_directory(U"japanese");
        process_instance instance(user_directory);

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvrui::set_application_name(U"easyvrui_japanese");
        japanese_ime ime(get_resource_directory(U"rime/japanese"), user_directory, candidate_window_configuration_t{});
        ime.register_provider(easyvrui::input_role_t::ime, false, U"EasyVRUI日本語", U"ja");
        ime.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}