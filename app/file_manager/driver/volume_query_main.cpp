#include "volume_query.h"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

int wmain(int argc, wchar_t **argv)
{
    try
    {
        if(argc != 3)
        {
            return 1;
        }

        size_t consumed = 0u;
        uint64_t pipe_value = std::stoull(argv[1], &consumed);

        if(consumed != std::wstring(argv[1]).size())
        {
            return 1;
        }

        return volume_query::run_worker(argv[2], pipe_value);
    }
    catch(const std::exception &)
    {
        return 1;
    }
}