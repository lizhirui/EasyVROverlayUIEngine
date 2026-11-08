#pragma once

#include "easyvr/control/window.h"
#include "easyvr/input/input_provider.h"
#include "easyvr/localization/language_pack.h"
#include "easyvr/common/value.h"
#include <cstdint>
#include <memory>
#include <string>

using easyvr::font_t;
using easyvr::input_provider;
using easyvr::input_ui_state_t;
using easyvr::window;
using std::shared_ptr;
using std::u32string;

class virtual_keyboard : public input_provider
{
    private:
        inline static const u32string VIRTUAL_KEYBOARD_NAME = U"__virtual_keyboard";
        static constexpr uint32_t KEY_BACKGROUND_COLOR = 0x1c3049ffu;
        static constexpr uint64_t DEFAULT_KEY_WIDTH = 52u;
        static constexpr uint64_t NUMPAD_KEY_WIDTH = 64u;
        static constexpr uint64_t DEFAULT_KEY_HEIGHT = 44u;
        static constexpr uint64_t PANEL_LOGICAL_WIDTH = 1360u;
        static constexpr uint64_t PANEL_LOGICAL_HEIGHT = 472u;
        static constexpr uint64_t KEY_FONT_SIZE = uint64_t{14u};
        static constexpr double PANEL_PHYSICAL_SCALE = 1.05;
        static constexpr double VERTICAL_GAP = 0.04;
        static constexpr double DEPTH_OFFSET = 0.025;
        class implementation;
        shared_ptr<implementation> state;
        easyvr::language_pack &translation_table = easyvr::language_pack::get_current();
        uint64_t uniform_font_size = KEY_FONT_SIZE;
        bool active = false;
        shared_ptr<window> panel;
        bool dismissed = false;
        bool physical = false;
        bool shift = false;
        bool capital_lock = false;
        bool ctrl = false;
        bool alt = false;
        bool meta = false;
        bool num_lock = true;

        font_t get_keyboard_font() const;
        void add_key(const char *name, const char *language_key, const char *lower, const char *upper, const char *command, const char *alternate, uint64_t left, uint64_t top, uint64_t width, uint64_t height);
        void add_text(const char *name, const char *lower, const char *upper, uint64_t left, uint64_t top, uint64_t width = DEFAULT_KEY_WIDTH, uint64_t height = DEFAULT_KEY_HEIGHT);
        void add_command(const char *name, const char *caption, const char *command, uint64_t left, uint64_t top, uint64_t width = DEFAULT_KEY_WIDTH, uint64_t height = DEFAULT_KEY_HEIGHT, const char *language_key = "");
        void add_numpad(const char *name, const char *caption, const char *text, const char *alternate, uint64_t left, uint64_t top, uint64_t width = NUMPAD_KEY_WIDTH, uint64_t height = DEFAULT_KEY_HEIGHT);
        void build_keyboard();
        void build_provider_selector();
        void refresh_provider_list(bool force = false);
        void select_provider(easyvr::input_role_t selected_role);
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
        void set_language(const u32string &code);
};