#pragma once

#include "pinyin_candidate_ui.h"
#include "rime_engine.h"
#include "ime_language.h"
#include "preedit_label.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct candidate_window_configuration_t
{
    std::u32string title = U"EasyVRUI拼音";
    std::u32string native_mode_text = U"拼音";
    std::u32string empty_preedit_text = U"输入拼音";
    std::u32string font_family = U"Microsoft YaHei UI";
};

class candidate_window : public pinyin_candidate_ui
{
    private:
        static constexpr char32_t LANGUAGE_KEY_IME_PREVIOUS_PAGE[] = U"ime_previous_page";
        static constexpr char32_t LANGUAGE_KEY_IME_NEXT_PAGE[] = U"ime_next_page";
        static constexpr char32_t ASCII_MODE_TEXT[] = U"ABC";
        static constexpr size_t MINIMUM_CANDIDATE_WEIGHT = 4u;
        static constexpr size_t CANDIDATE_LABEL_WEIGHT = 3u;
        class candidate_button;
        candidate_window_configuration_t configuration;
        ime_language translation_table;
        std::shared_ptr<preedit_label> label_preedit;
        std::vector<std::shared_ptr<candidate_button>> candidate_button_list;
        std::function<void(size_t)> candidate_handler;
        std::function<void(bool)> page_handler;
        std::function<void(bool)> ascii_handler;
        bool active = false;
        bool physical = false;
        bool composing = false;
        bool ascii_mode = false;
        uint64_t expanded_height = 0u;
        easyvrui::rectangle_t candidate_rectangle;

        easyvrui::font_t get_candidate_font() const;
        void candidate_button_click(size_t index);
        void page_button_click(bool backward);
        void button_mode_click();
        void initialize_header();
        void refresh_candidate_list(size_t count);
        void update_visibility();

    public:
        candidate_window(candidate_window_configuration_t config = {});
        ~candidate_window() override;
        virtual void set_action_handler(std::function<void(size_t)> select_handler, std::function<void(bool)> change_page_handler, std::function<void(bool)> change_ascii_handler);
        virtual void set_input_state(const easyvrui::input_ui_state_t &state);
        virtual void set_context(const input_context_t &context, bool use_ascii);
};