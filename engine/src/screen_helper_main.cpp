#include "driver/graphics/screen_helper_server.h"
#include "driver/process/stop_signal.h"
#include "localization/error_language.h"
#include <charconv>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>

using namespace std;

template <typename value_type>
bool parse_number(wstring_view text, value_type &value)
{
    string encoded;
    encoded.reserve(text.size());

    for(wchar_t character : text)
    {
        if((character < L'0') || (character > L'9'))
        {
            return false;
        }

        encoded.push_back(static_cast<char>(character));
    }

    auto result = from_chars(encoded.data(), encoded.data() + encoded.size(), value);
    return (result.ec == errc{}) && (result.ptr == (encoded.data() + encoded.size()));
}

int32_t wmain(int32_t count, wchar_t *argument_list[])
{
    try
    {
        if((count != 7) || (wstring_view(argument_list[1]) != L"--screen-helper"))
        {
            return 2;
        }

        uint32_t process_id = 0u;
        uint64_t creation_time = 0u;

        if(!parse_number(wstring_view(argument_list[3]), process_id) || !parse_number(wstring_view(argument_list[4]), creation_time))
        {
            return 2;
        }

        stop_signal::get_instance().watch_service(argument_list[5], argument_list[6]);
        screen_helper_server server(argument_list[2], process_id, creation_time);
        return server.run();
    }
    catch(const exception &error)
    {
        (cerr << get_localized_error_message(error)) << '\n';
        return 1;
    }
}