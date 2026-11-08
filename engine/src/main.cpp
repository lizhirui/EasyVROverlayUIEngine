#include "core/engine_host.h"
#include "localization/error_language.h"
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t wmain()
{
    try
    {
        engine_host host;
        return host.run();
    }
    catch(const exception &error)
    {
        (cerr << get_localized_error_message(error)) << '\n';
        return 1;
    }
}