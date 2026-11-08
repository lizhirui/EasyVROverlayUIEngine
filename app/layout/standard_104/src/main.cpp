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