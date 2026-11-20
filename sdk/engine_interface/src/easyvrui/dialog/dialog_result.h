#pragma once

#include <cstdint>

namespace easyvrui
{
    enum class dialog_result_t : uint32_t
    {
        none = 0u,
        ok = 1u,
        cancel = 2u,
        abort = 3u,
        retry = 4u,
        ignore = 5u,
        yes = 6u,
        no = 7u
    };
}