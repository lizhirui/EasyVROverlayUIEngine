#pragma once

#include "control/window.h"
#include <memory>
#include <string>

namespace easyvr
{
    class dialog_window : public window
    {
        private:
            static constexpr double DIALOG_LEFT_OFFSET = 0.04;
            static constexpr double DIALOG_TOP_OFFSET = 0.04;
            static constexpr double DIALOG_DEPTH_OFFSET = -0.03;

        protected:
            ENGINE_INTERFACE_API explicit dialog_window(const std::u32string &name);

        public:
            ENGINE_INTERFACE_API std::shared_ptr<dialog_future> show_dialog(window &owner_window);
    };
}