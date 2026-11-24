#include "driver/process/engine_service.h"
#include "localization/error_language.h"
#include <cstdint>
#include <exception>
#include <iostream>

int32_t wmain(int32_t count, wchar_t *argument_list[])
{
    try
    {
        return engine_service::run_command(count, argument_list);
    }
    catch(const std::exception &error)
    {
        (std::cerr << get_localized_error_message(error)) << '\n';
        return 1;
    }
}