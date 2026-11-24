#pragma once

#include "dialog_window.h"
#include <memory>
#include <string>

namespace easyvrui
{
    class button;
    class label;
    class textbox;

    class inputbox_window : public dialog_window
    {
        private:
            static constexpr uint64_t WINDOW_WIDTH = 640u;
            static constexpr uint64_t WINDOW_HEIGHT = 222u;
            static constexpr uint64_t CONTENT_MARGIN = 16u;
            static constexpr uint64_t PROMPT_TOP = 16u;
            static constexpr uint64_t PROMPT_HEIGHT = 36u;
            static constexpr uint64_t INPUT_TOP = 68u;
            static constexpr uint64_t INPUT_HEIGHT = 48u;
            static constexpr uint64_t BOTTOM_MARGIN = 16u;
            static constexpr uint64_t ACTION_HEIGHT = 46u;
            static constexpr uint64_t ACTION_WIDTH = 128u;
            static constexpr uint64_t ACTION_GAP = 16u;
            static constexpr uint64_t ACTION_TOP = (WINDOW_HEIGHT - BOTTOM_MARGIN) - ACTION_HEIGHT;
            static constexpr uint64_t ACTION_LEFT = (WINDOW_WIDTH - ((ACTION_WIDTH * 2u) + ACTION_GAP)) / 2u;
            std::shared_ptr<label> prompt_label;
            std::shared_ptr<textbox> value_textbox;
            std::shared_ptr<button> button_ok;
            std::shared_ptr<button> button_cancel;
            bool accepted = false;

            void button_ok_click();
            void button_cancel_click();
            void value_textbox_key_down(key_event_args_t &event);

        public:
            explicit inputbox_window(const std::u32string &name);
            ~inputbox_window() override;
            using dialog_window::show;

            const std::u32string &get_prompt() const;
            void set_prompt(const std::u32string &value);
            const std::u32string &get_text() const;
            bool get_accepted() const;
            void set_text(const std::u32string &value);
            uint64_t get_max_length() const;
            void set_max_length(uint64_t value);
    };
}