#include "driver/process_instance.h"
#include "rime_ime.h"
#include "application_environment.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>

using namespace std;

int wmain(int argc, wchar_t *argv[])
{
    static constexpr char32_t RESOURCE_DIRECTORY[] = U"rime/chinese_pinyin";
    static constexpr char32_t APPLICATION_NAME[] = U"chinese_pinyin";
    static constexpr char SCHEMA_ID[] = "easyvrui_pinyin";

    try
    {
        if((argc == 3) && (wstring_view(argv[1]) == L"--prepare-user"))
        {
            filesystem::path user_directory(argv[2]);
            process_instance instance(user_directory);

            if(!instance.get_acquired())
            {
                return 1;
            }

            rime_engine engine(get_resource_directory(RESOURCE_DIRECTORY), user_directory, SCHEMA_ID);
            return 0;
        }

        if(argc != 1)
        {
            return 2;
        }

        auto user_directory = get_user_data_directory(APPLICATION_NAME);
        process_instance import_guard(user_directory, L".easyvrui.import.lock");

        if(!import_guard.get_acquired())
        {
            return 0;
        }

        process_instance instance(user_directory);

        if(!instance.get_acquired())
        {
            return 0;
        }

        easyvrui::set_application_name(U"easyvrui_pinyin");
        rime_ime ime(get_resource_directory(RESOURCE_DIRECTORY), user_directory, SCHEMA_ID, candidate_window_configuration_t{});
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