#pragma once

#include "common/value.h"
#include "dialog/file_open_dialog.h"
#include <memory>

namespace easyvrui
{
    class window;
    class dialog_window;
    class file_dialog_window;

    class dialog_context
    {
        private:
            static constexpr char CANCEL_RESULT[] = "cancel";

            static std::shared_ptr<window> get_owner(window *owner);

        public:
            static bool is_cancelled(const json &value);
            static json wait(const std::shared_ptr<dialog_window> &dialog, window *owner);
            static void configure_file(file_dialog_window &dialog, const file_dialog_option_t &option);
    };
}