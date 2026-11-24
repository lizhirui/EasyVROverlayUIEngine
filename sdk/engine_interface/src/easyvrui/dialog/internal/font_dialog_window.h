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
            static constexpr uint64_t WINDOW_WIDTH = 880u;
            static constexpr uint64_t WINDOW_HEIGHT = 712u;
            static constexpr uint64_t PREVIEW_FONT_MAXIMUM = 72u;
            static constexpr rectangle_t FAMILY_RECTANGLE{16u, 44u, 520u, 44u};
            static constexpr rectangle_t FAMILY_LIST_RECTANGLE{16u, 100u, 520u, 320u};
            static constexpr rectangle_t SIZE_RECTANGLE{580u, 44u, 284u, 44u};
            static constexpr rectangle_t BOLD_RECTANGLE{580u, 124u, 284u, 40u};
            static constexpr rectangle_t ITALIC_RECTANGLE{580u, 176u, 284u, 40u};
            static constexpr rectangle_t UNDERLINE_RECTANGLE{580u, 228u, 284u, 40u};
            static constexpr rectangle_t STRIKETHROUGH_RECTANGLE{580u, 280u, 284u, 40u};
            static constexpr rectangle_t PREVIEW_RECTANGLE{16u, 472u, 848u, 100u};
            static constexpr rectangle_t ERROR_RECTANGLE{16u, 582u, 848u, 28u};
            static constexpr rectangle_t FAMILY_LABEL_RECTANGLE{16u, 8u, 520u, 28u};
            static constexpr rectangle_t SIZE_LABEL_RECTANGLE{580u, 8u, 284u, 28u};
            static constexpr rectangle_t PREVIEW_LABEL_RECTANGLE{16u, 432u, 848u, 32u};
            static constexpr uint64_t ACTION_WIDTH = 140u;
            static constexpr uint64_t ACTION_HEIGHT = 44u;
            static constexpr uint64_t ACTION_GAP = 12u;
            static constexpr uint64_t BOTTOM_MARGIN = 16u;
            static constexpr uint64_t ACTION_TOP = (WINDOW_HEIGHT - BOTTOM_MARGIN) - ACTION_HEIGHT;
            static constexpr uint64_t DEFAULT_BUTTON_LEFT = (WINDOW_WIDTH - ((ACTION_WIDTH * 3u) + (ACTION_GAP * 2u))) / 2u;
            static constexpr uint64_t OK_BUTTON_LEFT = (DEFAULT_BUTTON_LEFT + ACTION_WIDTH) + ACTION_GAP;
            static constexpr uint64_t CANCEL_BUTTON_LEFT = (OK_BUTTON_LEFT + ACTION_WIDTH) + ACTION_GAP;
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
            std::shared_ptr<checkbox> underline_checkbox;
            std::shared_ptr<checkbox> strikethrough_checkbox;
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
            void editor_key_down(key_event_args_t &event);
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
            dialog_result_t show_dialog(window &owner_window) override;
    };
}