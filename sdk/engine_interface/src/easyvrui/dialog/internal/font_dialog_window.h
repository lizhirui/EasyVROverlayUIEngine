#pragma once

#include "dialog_window.h"
#include "common/value.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    class button;
    class checkbox;
    class label;
    class listbox;
    class textbox;

    class font_dialog_window : public dialog_window
    {
        private:
            static constexpr uint64_t WINDOW_WIDTH = 920u;
            static constexpr uint64_t WINDOW_HEIGHT = 800u;
            static constexpr uint64_t PREVIEW_FONT_MAXIMUM = 72u;
            static constexpr rectangle_t FAMILY_RECTANGLE{36u, 112u, 520u, 44u};
            static constexpr rectangle_t FAMILY_LIST_RECTANGLE{36u, 168u, 520u, 320u};
            static constexpr rectangle_t SIZE_RECTANGLE{600u, 112u, 240u, 44u};
            static constexpr rectangle_t BOLD_RECTANGLE{600u, 192u, 240u, 40u};
            static constexpr rectangle_t ITALIC_RECTANGLE{600u, 244u, 240u, 40u};
            static constexpr rectangle_t PREVIEW_RECTANGLE{36u, 540u, 848u, 100u};
            static constexpr rectangle_t ERROR_RECTANGLE{36u, 650u, 848u, 28u};
            static constexpr rectangle_t FAMILY_LABEL_RECTANGLE{36u, 76u, 520u, 28u};
            static constexpr rectangle_t SIZE_LABEL_RECTANGLE{600u, 76u, 240u, 28u};
            static constexpr rectangle_t PREVIEW_LABEL_RECTANGLE{36u, 500u, 848u, 32u};
            static constexpr uint64_t ACTION_TOP = 698u;
            static constexpr uint64_t ACTION_WIDTH = 140u;
            static constexpr uint64_t ACTION_HEIGHT = 44u;
            static constexpr uint64_t DEFAULT_BUTTON_LEFT = 36u;
            static constexpr uint64_t OK_BUTTON_LEFT = 580u;
            static constexpr uint64_t CANCEL_BUTTON_LEFT = 744u;
            font_t font;
            font_t original_font;
            font_t default_font;
            bool accepted = false;
            bool synchronizing = false;
            std::vector<std::u32string> family_list;
            std::shared_ptr<textbox> family_textbox;
            std::shared_ptr<listbox> family_listbox;
            std::shared_ptr<textbox> size_textbox;
            std::shared_ptr<checkbox> bold_checkbox;
            std::shared_ptr<checkbox> italic_checkbox;
            std::shared_ptr<label> preview_label;
            std::shared_ptr<label> error_label;
            std::shared_ptr<button> button_ok;
            std::shared_ptr<button> button_cancel;
            std::shared_ptr<button> button_default;

            static font_t resolve_font(const font_t &value);
            void refresh_preview();
            void reveal_font_family();
            bool update_font_from_editor();
            void refresh_editor();
            void family_listbox_selection_changed();
            void editor_key_down(event_data_t &event);
            void button_ok_click();
            void button_cancel_click();
            void button_default_click();

        public:
            explicit font_dialog_window(const std::u32string &name);
            ~font_dialog_window() override;
            const font_t &get_font() const;
            void set_font(const font_t &value);
            const font_t &get_default_font() const;
            void set_default_font(const font_t &value);
            bool get_accepted() const;
            const std::vector<std::u32string> &get_font_family_list() const;
            void show() override;
            std::shared_ptr<dialog_future> show_dialog(window &owner_window);
    };
}