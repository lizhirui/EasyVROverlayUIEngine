#pragma once

#include "event_signal.h"

namespace easyvr
{
    class control_base;

    template <typename... argument_type_list>
    using event_container = event_signal<control_base, argument_type_list...>;
}