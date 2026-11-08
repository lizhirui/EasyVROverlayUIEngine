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
        english_ime ime;
        ime.register_provider(easyvr::input_role_t::ime, true, U"english");
        ime.run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}