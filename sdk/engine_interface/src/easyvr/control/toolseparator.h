#pragma once

#include "control.h"

namespace easyvr
{
    class toolseparator : public control
    {
        private:
            static constexpr double VERTICAL_PADDING = 6.0;

        protected:
            void render(render_context &context) const override;

        public:
            static constexpr uint64_t WIDTH = 8u;

            explicit toolseparator(const u32string &name);
    };
}