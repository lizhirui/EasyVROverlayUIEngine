#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <functional>
#include <string_view>

namespace easyvrui
{
    using std::hash;
    using std::u32string_view;

    class u32string_hash
    {
        public:
            using is_transparent = void;

            ENGINE_INTERFACE_API size_t operator()(u32string_view value) const noexcept;
    };
}