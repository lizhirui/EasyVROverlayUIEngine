#pragma once

#include "common/error.h"
#include <cstdint>
#include <source_location>
#include <string_view>

class graphics_error : public engine_error
{
    private:
        bool recovery_required;
        bool drawing_invalid;

        static string get_error_code(int32_t result);

    public:
        graphics_error(int32_t result, string_view expression, const char *operation, const source_location &location = source_location::current());
        bool requires_recovery() const;
        bool is_drawing_invalid() const;
};