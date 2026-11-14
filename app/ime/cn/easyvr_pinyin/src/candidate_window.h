#pragma once

#include "rime_engine.h"
#include "ime_language.h"
#include "easyvr/control/button.h"
#include "preedit_label.h"
#include "easyvr/control/window.h"
#include "easyvr/input/input_provider.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct candidate_window_configuration_t
{
    std::u32string title = U"EasyVR拼音";
    std::u32string native_mode_text = U"拼音";
    std::u32string empty_preedit_text = U"输入拼音";
    std::u32string font_family = U"Microsoft YaHei UI";
};

class candidate_window : public easyvr::window
{
    private:
        static constexpr char32_t LANGUAGE_KEY_IME_PREVIOUS_PAGE[] = U"ime_previous_page";
        static constexpr char32_t LANGUAGE_KEY_IME_NEXT_PAGE[] = U"ime_next_page";
        static constexpr char32_t ASCII_MODE_TEXT[] = U"ABC";
        static constexpr uint64_t PANEL_WIDTH = 1360u;
        static constexpr uint64_t PANEL_HEIGHT = 48u;
        static constexpr uint64_t ROW_HEIGHT = 24u;
        static constexpr uint64_t EDGE_INSET = 4u;
        static constexpr uint64_t MODE_WIDTH = 144u;
        static constexpr uint64_t PAGE_WIDTH = 144u;
        static constexpr uint64_t PAGE_BUTTON_COUNT = 2u;
        static constexpr uint64_t INSET_SIDE_COUNT = 2u;
        static constexpr size_t MINIMUM_CANDIDATE_WEIGHT = 4u;
        static constexpr size_t CANDIDATE_LABEL_WEIGHT = 3u;
        static constexpr uint64_t FONT_SIZE = 18u;
        static constexpr uint32_t PANEL_BACKGROUND_COLOR = 0x14253bffu;
        static constexpr uint32_t CANDIDATE_BACKGROUND_COLOR = 0x1c3049ffu;
        static constexpr uint32_t TEXT_COLOR = 0xffffffffu;
        class candidate_button;
        candidate_window_configuration_t configuration;
        ime_language translation_table;
        std::shared_ptr<preedit_label> label_preedit;
        std::shared_ptr<easyvr::button> button_mode;
        std::shared_ptr<easyvr::button> button_previous;
        std::shared_ptr<easyvr::button> button_next;
        std::vector<std::shared_ptr<candidate_button>> candidate_button_list;
        std::function<void(size_t)> candidate_handler;
        std::function<void(bool)> page_handler;
        std::function<void(bool)> ascii_handler;
        bool active = false;
        bool ascii_mode = false;

        easyvr::font_t get_candidate_font() const;
        void candidate_button_click(size_t index);
        void page_button_click(bool backward);
        void button_mode_click();
        void build_header();
        void refresh_candidate_list(size_t count);

    public:
        candidate_window(candidate_window_configuration_t config = {});
        ~candidate_window() override;
        virtual void set_action_handler(std::function<void(size_t)> select_handler, std::function<void(bool)> change_page_handler, std::function<void(bool)> change_ascii_handler);
        virtual void set_input_state(const easyvr::input_ui_state_t &state);
        virtual void set_context(const input_context_t &context, bool use_ascii);
};