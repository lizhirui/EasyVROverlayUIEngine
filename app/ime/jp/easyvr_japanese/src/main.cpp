#include "driver/process/process_instance.h"
#include "easyvr/application.h"
#include "japanese_ime.h"
#include "application_environment.h"
#include "easyvr/common/error_diagnostic.h"
#include <cstdint>
#include <exception>
#include <iostream>
#include <utility>

using namespace std;

int32_t main()
{
    try
    {
        easyvr::process_instance instance(U"easyvr_japanese");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvr::set_session_name(U"easyvr_japanese");
        candidate_window_configuration_t configuration;
        configuration.title = U"EasyVR日本語";
        configuration.native_mode_text = U"かな";
        configuration.empty_preedit_text = U"ローマ字で入力";
        configuration.font_family = U"Yu Gothic UI";
        japanese_ime ime(get_resource_directory(U"rime/japanese"), get_user_data_directory(U"japanese"), move(configuration));
        ime.register_provider(easyvr::input_role_t::ime, false, U"EasyVR日本語", U"ja");
        ime.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}