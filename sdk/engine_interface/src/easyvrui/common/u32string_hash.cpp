#include "u32string_hash.h"
#include <cstddef>
#include <functional>
#include <string_view>

namespace easyvrui
{
    using namespace std;

    size_t u32string_hash::operator()(u32string_view value) const noexcept
    {
        return hash<u32string_view>{}(value);
    }
}