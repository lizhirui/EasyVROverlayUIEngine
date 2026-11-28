#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct japanese_query_part_t
{
    size_t text_end = 0u;
    size_t input_end = 0u;
};

struct japanese_query_t
{
    std::u32string text;
    std::vector<japanese_query_part_t> part_list;
};

enum class japanese_character_form_t
{
    hiragana,
    full_katakana,
    half_katakana,
    full_alphanumeric,
    half_alphanumeric
};

class japanese_composer
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit japanese_composer(const std::filesystem::path &resource_directory);
        ~japanese_composer();
        japanese_composer(const japanese_composer &) = delete;
        japanese_composer &operator=(const japanese_composer &) = delete;
        std::u32string get_display() const;
        size_t get_determined_length() const;
        std::u32string get_reading() const;
        size_t get_cursor() const;
        bool has_text() const;
        void insert_text(const std::u32string &text);
        bool erase_previous_character();
        bool erase_next_character();
        void set_cursor(size_t position);
        void move_cursor(int32_t offset);
        void finish_pending(bool resolve_n);
        void remove_prefix(size_t length);
        void set_katakana_mode(bool enabled);
        void convert_character_form(japanese_character_form_t form);
        void convert_script(bool katakana);
        std::optional<japanese_query_t> get_query() const;
        void clear();
};