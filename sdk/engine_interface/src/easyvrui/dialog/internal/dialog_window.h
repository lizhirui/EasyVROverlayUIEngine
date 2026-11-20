#pragma once

#include "control/window.h"
#include "common/value.h"
#include <string>

namespace easyvrui
{
    class dialog_window : public window
    {
        protected:
            explicit dialog_window(const std::u32string &name);
            bool complete(dialog_result_t value);
    };
}