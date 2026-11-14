#include "driver/process/process_instance.h"
#include "easyvr/application.h"
#include "rime_ime.h"
#include "application_environment.h"
#include "easyvr/common/error_diagnostic.h"
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>

using namespace std;

int32_t main()
{
    static constexpr char32_t RESOURCE_DIRECTORY[] = U"rime/chinese_pinyin";
    static constexpr char32_t APPLICATION_NAME[] = U"chinese_pinyin";
    static constexpr char SCHEMA_ID[] = "easyvr_pinyin";

    try
    {
        easyvr::process_instance instance(U"easyvr_pinyin");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvr::set_session_name(U"easyvr_pinyin");
        rime_ime ime(get_resource_directory(RESOURCE_DIRECTORY), get_user_data_directory(APPLICATION_NAME), SCHEMA_ID, candidate_window_configuration_t{});
        ime.register_provider(easyvr::input_role_t::ime, false, U"EasyVR拼音", U"zh");
        ime.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}