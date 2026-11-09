#pragma once

#include "japanese_composer.h"
#include "rime_engine.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/input/input_provider.h"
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
            easyvr::input_event_t event;
            easyvr::keyboard_key_t key = easyvr::keyboard_key_t::unknown;
            bool consumed = false;
        };

        static constexpr char SCHEMA_ID[] = "easyvr_japanese";
        static constexpr char32_t DELETE_CHARACTER = U'\x7f';
        static constexpr char32_t FIRST_UPPERCASE = U'A';
        static constexpr char32_t LAST_UPPERCASE = U'Z';
        static constexpr char32_t CASE_OFFSET = U'a' - U'A';
        rime_engine converter;
        japanese_composer composer;
        std::u32string prepared_text;
        std::u32string commit_buffer;
        std::optional<japanese_query_t> conversion_query;
        input_context_t candidate_context;
        std::unordered_map<std::u32string, key_state_t> key_state_map;
        bool ascii_mode = false;
        bool shift_armed = false;
        bool shift_used = false;

        static bool is_shift_key(easyvr::keyboard_key_t key);
        static bool is_plain_text(const easyvr::input_event_t &event);
        static std::optional<japanese_character_form_t> get_conversion_form(const easyvr::input_event_t &event, easyvr::keyboard_key_t key);
        bool has_composition() const;
        size_t get_consumed_length() const;
        std::u32string get_active_display() const;
        void cancel_conversion();
        void clear_composition();
        void learn_candidate(const input_candidate_t &candidate, const std::u32string &input);
        bool begin_conversion();
        bool cycle_candidate(int32_t direction);
        bool process_mode_shortcut(const easyvr::input_event_t &event, easyvr::keyboard_key_t key);
        bool process_pressed_key(const easyvr::input_event_t &event, easyvr::keyboard_key_t key);

    public:
        japanese_input_engine(const std::filesystem::path &resource_directory, const std::filesystem::path &user_directory);
        bool select_candidate(size_t index);
        bool change_page(bool backward);
        bool commit_visible();
        void set_ascii_mode(bool enabled);
        bool get_ascii_mode() const;
        bool process_key(const easyvr::input_event_t &event);
        input_context_t get_context() const;
        std::u32string get_commit();
        std::vector<easyvr::input_event_t> release_key_state();
        void clear();
};