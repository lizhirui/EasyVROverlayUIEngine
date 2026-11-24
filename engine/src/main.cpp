#include "core/engine_host.h"
#include "driver/process/stop_signal.h"
#include "driver/graphics/screen_helper_client.h"
#include "localization/error_language.h"
#include <cstdint>
#include <exception>
#include <iostream>
#include <string_view>

using namespace std;

int32_t wmain(int32_t count, wchar_t *argument_list[])
{
    try
    {
        bool managed = (count > 1) && (wstring_view(argument_list[1]) == L"--managed-engine");

        if(managed && (count != 5))
        {
            (cerr << "Invalid engine supervision arguments") << '\n';
            return 2;
        }

        if(managed)
        {
            auto &stop = stop_signal::get_instance();
            stop.watch_service(argument_list[2], argument_list[3]);
            screen_helper_client::configure(argument_list[4]);

            if(stop.is_requested())
            {
                return 0;
            }
        }

        engine_host host;
        return host.run(!managed);
    }
    catch(const exception &error)
    {
        (cerr << get_localized_error_message(error)) << '\n';
        return 1;
    }
}