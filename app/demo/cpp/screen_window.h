#pragma once

#include "screen_window_ui.h"
#include "driver/screen_list.h"
#include <easyvrui.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class screen_window : public screen_window_ui
{
    private:
        easyvrui::rectangle_t initial_screen_rectangle;
        easyvrui::rectangle_t initial_selector_rectangle;
        easyvrui::rectangle_t initial_status_rectangle;
        easyvrui::rectangle_t initial_frame_rate_rectangle;
        uint64_t horizontal_decoration = 0u;
        uint64_t vertical_decoration = 0u;
        uint64_t selector_right_margin = 0u;
        std::vector<screen_option_t> screen_option_list;

        void update_layout();
        void resize_display_area();
        void update_screen_selection();
        void update_frame_rate();
        void combobox_display_selection_changed(easyvrui::event_args_t &event);
        void screen_view_restored(easyvrui::event_args_t &event);
        void screen_view_unavailable(easyvrui::event_args_t &event);

    public:
        explicit screen_window(const std::u32string &name);
        ~screen_window() override;
};