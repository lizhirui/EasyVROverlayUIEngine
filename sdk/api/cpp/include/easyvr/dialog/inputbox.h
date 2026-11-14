#pragma once

#include "dialog_window.h"
#include <memory>
#include <string>

namespace easyvr
{
    class button;
    class label;
    class textbox;

    class inputbox : public dialog_window
    {
        private:
            static constexpr uint64_t WINDOW_WIDTH = 680u;
            static constexpr uint64_t WINDOW_HEIGHT = 310u;
            static constexpr uint64_t CONTENT_MARGIN = 36u;
            static constexpr uint64_t PROMPT_TOP = 84u;
            static constexpr uint64_t PROMPT_HEIGHT = 36u;
            static constexpr uint64_t INPUT_TOP = 136u;
            static constexpr uint64_t INPUT_HEIGHT = 48u;
            static constexpr uint64_t ACTION_TOP = 222u;
            static constexpr uint64_t ACTION_HEIGHT = 46u;
            static constexpr uint64_t OK_WIDTH = 120u;
            static constexpr uint64_t CANCEL_WIDTH = 128u;
            static constexpr uint64_t ACTION_GAP = 16u;
            std::shared_ptr<label> prompt_label;
            std::shared_ptr<textbox> value_textbox;
            std::shared_ptr<button> button_ok;
            std::shared_ptr<button> button_cancel;
            bool accepted = false;

            void button_ok_click();
            void button_cancel_click();
            void value_textbox_key_down(event_data_t &event);

        public:
            ENGINE_INTERFACE_API explicit inputbox(const std::u32string &name);
            ENGINE_INTERFACE_API ~inputbox() override;
            using dialog_window::show;

            ENGINE_INTERFACE_API static std::shared_ptr<inputbox> show(window &owner, const std::u32string &prompt, const std::u32string &title = U"", const std::u32string &initial_text = U"");
            ENGINE_INTERFACE_API const std::u32string &get_prompt() const;
            ENGINE_INTERFACE_API void set_prompt(const std::u32string &value);
            ENGINE_INTERFACE_API const std::u32string &get_text() const;
            ENGINE_INTERFACE_API bool get_accepted() const;
            ENGINE_INTERFACE_API void set_text(const std::u32string &value);
            ENGINE_INTERFACE_API uint64_t get_max_length() const;
            ENGINE_INTERFACE_API void set_max_length(uint64_t value);
    };
}