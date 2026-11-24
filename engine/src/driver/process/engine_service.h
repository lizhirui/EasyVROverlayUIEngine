#pragma once

#include <cstdint>

class engine_service
{
    private:
        class implementation;

    public:
        static int32_t run_command(int32_t count, wchar_t *argument_list[]);
};