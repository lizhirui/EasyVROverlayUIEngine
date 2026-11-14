#include "system_memory.h"
#include <Windows.h>
#include <cstdint>

uint64_t get_total_physical_memory_bytes()
{
    MEMORYSTATUSEX status{};
    status.dwLength = static_cast<DWORD>(sizeof(status));

    if(!GlobalMemoryStatusEx(&status))
    {
        return 0u;
    }

    return static_cast<uint64_t>(status.ullTotalPhys);
}