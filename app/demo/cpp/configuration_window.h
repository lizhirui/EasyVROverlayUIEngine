#pragma once

#include "easyvr/common/value.h"
#include "easyvr/control/window.h"
#include <string>

class configuration_window : public easyvr::window
{
    private:
        static constexpr easyvr::rectangle_t WINDOW_RECTANGLE{0u, 0u, 640u, 330u};
        static constexpr easyvr::rectangle_t INFO_RECTANGLE{24u, 72u, 590u, 30u};
        static constexpr easyvr::rectangle_t VALUE_RECTANGLE{24u, 124u, 590u, 42u};
        static constexpr easyvr::rectangle_t APPLY_RECTANGLE{24u, 220u, 280u, 44u};
        static constexpr easyvr::rectangle_t CANCEL_RECTANGLE{330u, 220u, 280u, 44u};

        void button_ok_click(easyvr::event_data_t &event);
        void button_cancel_click(easyvr::event_data_t &event);

    public:
        explicit configuration_window(const std::u32string &name);
};