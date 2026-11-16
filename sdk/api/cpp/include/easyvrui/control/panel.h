#pragma once

#include "engine_interface_api.h"
#include "container_control.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    class panel : public container_control
    {
        protected:
            ENGINE_INTERFACE_API panel(const u32string &name, const u32string &type);

        public:
            ENGINE_INTERFACE_API explicit panel(const u32string &name);
    };
}