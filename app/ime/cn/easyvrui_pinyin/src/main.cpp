#include "driver/process_instance.h"
#include "rime_ime.h"
#include "application_environment.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>

using namespace std;

int32_t main()
{
    static constexpr char32_t RESOURCE_DIRECTORY[] = U"rime/chinese_pinyin";
    static constexpr char32_t APPLICATION_NAME[] = U"chinese_pinyin";
    static constexpr char SCHEMA_ID[] = "easyvrui_pinyin";

    try
    {
        process_instance instance(U"easyvrui_pinyin");

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvrui::set_application_name(U"easyvrui_pinyin");
        rime_ime ime(get_resource_directory(RESOURCE_DIRECTORY), get_user_data_directory(APPLICATION_NAME), SCHEMA_ID, candidate_window_configuration_t{});
        ime.register_provider(easyvrui::input_role_t::ime, false, U"EasyVRUI拼音", U"zh");
        ime.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}