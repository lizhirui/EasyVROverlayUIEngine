#pragma once

#include "driver/screen_list.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/label.h"
#include "easyvr/control/screen.h"
#include "easyvr/control/window.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class screen_window : public easyvr::window
{
    private:
        static constexpr uint64_t WINDOW_WIDTH = 1024u;
        static constexpr uint64_t WINDOW_HEIGHT = 768u;
        static constexpr uint64_t CONTENT_MARGIN = 24u;
        static constexpr uint64_t SELECTOR_LEFT = 156u;
        static constexpr uint64_t BODY_TOP = 178u;
        static constexpr uint64_t BODY_BOTTOM_MARGIN = 32u;
        static constexpr uint64_t DISPLAY_FONT_SIZE = 20u;
        static constexpr uint64_t SELECTOR_FONT_SIZE = 20u;
        static constexpr uint64_t SELECTOR_ROW_HEIGHT = 32u;
        static constexpr uint64_t STATUS_FONT_SIZE = 18u;
        static constexpr uint64_t TITLE_FONT_SIZE = 20u;
        static constexpr easyvr::rectangle_t DISPLAY_LABEL_RECTANGLE{24u, 80u, 120u, 40u};
        static constexpr easyvr::rectangle_t DISPLAY_SELECTOR_RECTANGLE{156u, 78u, 844u, 44u};
        static constexpr easyvr::rectangle_t STATUS_RECTANGLE{24u, 138u, 976u, 28u};
        static constexpr uint32_t SCREEN_BACKGROUND_COLOR = 0x000000ffu;
        std::vector<screen_option_t> screen_option_list;
        std::shared_ptr<easyvr::label> display_label;
        std::shared_ptr<easyvr::combobox> display_selector;
        std::shared_ptr<easyvr::label> error_label;
        std::shared_ptr<easyvr::screen> screen_view;

        void update_layout();
        void update_screen_selection();
        void display_selector_selection_changed(easyvr::event_data_t &event);
        void screen_view_restored(easyvr::event_data_t &event);
        void screen_view_unavailable(easyvr::event_data_t &event);

    public:
        explicit screen_window(const std::u32string &name);
        ~screen_window() override;
};