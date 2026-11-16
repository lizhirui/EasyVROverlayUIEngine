#pragma once

#include "keyboard_language.h"
#include <easyvrui.h>
#include <cstdint>
#include <memory>
#include <string>

using easyvrui::font_t;
using easyvrui::input_provider;
using easyvrui::input_ui_state_t;
using std::shared_ptr;
using std::u32string;

class virtual_keyboard : public input_provider
{
    private:
        inline static const u32string VIRTUAL_KEYBOARD_NAME = U"__virtual_keyboard";
        static constexpr uint64_t KEY_FONT_SIZE = 14u;
        static constexpr uint32_t KEY_BACKGROUND_COLOR = 0x1c3049ffu;
        class implementation;
        class keyboard_window;
        shared_ptr<implementation> state;
        keyboard_language translation_table;
        uint64_t uniform_font_size = KEY_FONT_SIZE;
        bool active = false;
        shared_ptr<keyboard_window> panel;
        bool dismissed = false;
        bool physical = false;
        bool shift = false;
        bool capital_lock = false;
        bool ctrl = false;
        bool alt = false;
        bool meta = false;
        bool num_lock = true;

        font_t get_keyboard_font() const;
        void add_key(const char *name, const char *language_key, const char *lower, const char *upper, const char *command, const char *alternate);
        void build_keyboard();
        void close_keyboard() noexcept;
        void refresh_language();
        void refresh_keyboard();
        void release_modifier_state(bool send_release = true);
        void activate_key(uint64_t control);
        void send_modifier_event(const u32string &key, bool pressed);
        void send_key(const u32string &key, bool shifted = false, bool controlled = false, const u32string &text = U"", bool alternate = false, bool system = false);

    protected:
        void process_state(input_ui_state_t &input_state) override;
        void process_drain() override;

    public:
        virtual_keyboard();
        ~virtual_keyboard();
        void hide_keyboard();
};