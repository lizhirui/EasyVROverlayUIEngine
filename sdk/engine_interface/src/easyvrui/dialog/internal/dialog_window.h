#pragma once

#include "control/window.h"
#include "common/value.h"
#include <string>

namespace easyvrui
{
    class dialog_window : public window
    {
        private:
            json result_value;

        protected:
            explicit dialog_window(const std::u32string &name);

        public:
            const json &get_result_value() const;
            bool close(const json &result = nullptr, bool force = false) override;
    };
}