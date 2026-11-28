#pragma once

#include "japanese_composer.h"
#include "kana_decoder.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class japanese_input_engine
{
    private:
        struct key_state_t
        {
            easyvrui::input_event_t event;
            easyvrui::keyboard_key_t key = easyvrui::keyboard_key_t::unknown;
            bool consumed = false;
        };

        static constexpr size_t PAGE_SIZE = 9u;
        static constexpr size_t CANDIDATE_LIMIT = 45u;
        static constexpr char32_t DELETE_CHARACTER = U'\x7f';
        static constexpr char32_t FIRST_UPPERCASE = U'A';
        static constexpr char32_t LAST_UPPERCASE = U'Z';
        static constexpr char32_t CASE_OFFSET = U'a' - U'A';
        kana_decoder converter;
        japanese_composer composer;
        std::vector<conversion_segment_t> segment_list;
        size_t focus = 0u;
        size_t selected = 0u;
        std::vector<std::u32string> option_list;
        std::u32string prediction_reading;
        std::u32string confirmed_prefix;
        std::u32string commit_buffer;
        std::unordered_map<std::u32string, key_state_t> key_state_map;
        bool ascii_mode = false;
        bool shift_armed = false;
        bool shift_used = false;

        static bool is_shift_key(easyvrui::keyboard_key_t key);
        static bool is_plain_text(const easyvrui::input_event_t &event);
        static std::optional<japanese_character_form_t> get_conversion_form(const easyvrui::input_event_t &event, easyvrui::keyboard_key_t key);
        bool has_composition() const;
        void refresh_prediction();
        void refresh_focus();
        void move_focus(bool backward, bool resize);
        void set_selection(size_t index);
        std::u32string get_active_display() const;
        void cancel_conversion();
        void clear_composition();
        bool begin_conversion();
        bool cycle_candidate(int32_t direction);
        bool process_mode_shortcut(const easyvrui::input_event_t &event, easyvrui::keyboard_key_t key);
        bool process_pressed_key(const easyvrui::input_event_t &event, easyvrui::keyboard_key_t key);

    public:
        japanese_input_engine(const std::filesystem::path &resource_directory, const std::filesystem::path &user_directory);
        bool select_candidate(size_t index);
        bool change_page(bool backward);
        bool commit_visible();
        void set_ascii_mode(bool enabled);
        bool get_ascii_mode() const;
        bool process_key(const easyvrui::input_event_t &event);
        input_context_t get_context();
        std::u32string get_commit();
        std::vector<easyvrui::input_event_t> release_key_state();
        void clear();
};