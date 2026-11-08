#pragma once

#include <optional>

namespace easyvr
{
    using std::optional;

    template <typename value_type>
    inline constexpr bool IS_OPTIONAL_TYPE = false;

    template <typename value_type>
    inline constexpr bool IS_OPTIONAL_TYPE<optional<value_type>> = true;
}