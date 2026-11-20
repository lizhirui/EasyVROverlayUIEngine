#pragma once

#include "configuration_window_ui.h"
#include <easyvrui.h>
#include <memory>
#include <string>

class configuration_window : public configuration_window_ui
{
    private:
        void button_ok_click(easyvrui::event_args_t &event);
        void button_cancel_click(easyvrui::event_args_t &event);

    public:
        explicit configuration_window(const std::u32string &name);
        ~configuration_window() override;
};