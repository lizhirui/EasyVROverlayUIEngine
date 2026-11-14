#include "property_change_guard.h"
#include "control_base.h"
#include <exception>

namespace easyvr
{
    property_change_guard::property_change_guard(control_base &owner) : owner(owner), retained_owner(owner.weak_from_this().lock()), exception_count(std::uncaught_exceptions())
    {
        owner.begin_change();
    }

    property_change_guard::~property_change_guard() noexcept(false)
    {
        if(std::uncaught_exceptions() != exception_count)
        {
            owner.change_depth--;
            return;
        }

        owner.finish_change();
    }
}