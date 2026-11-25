#include "volume_query.h"
#include <exception>
#include <string_view>

int wmain(int argc, wchar_t **argv)
{
    try
    {
        return ((argc == 2) && (std::wstring_view(argv[1]) == L"--worker")) ? volume_query::run_worker() : 1;
    }
    catch(const std::exception &)
    {
        return 1;
    }
}