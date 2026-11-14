#pragma once

#include "easyvr/control/tabpage.h"
#include <cstdint>
#include <memory>

class drawing_image;

namespace easyvr
{
    class color_dialog;
    class control_base;
}

class toolbar_demo_page : public easyvr::tabpage
{
    private:
        static constexpr uint32_t INITIAL_COLOR = 0x4cb8ffffu;
        std::shared_ptr<easyvr::color_dialog> dialog_color;

        static void open_color_dialog(easyvr::control_base &source);
        static std::shared_ptr<const drawing_image> create_icon(const std::u32string &name);

    public:
        explicit toolbar_demo_page(const std::u32string &name);
};