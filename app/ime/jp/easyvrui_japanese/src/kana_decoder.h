#pragma once

#include <easyvrui.h>
#include <cstddef>
#include <filesystem>
#include <map>
#include <utility>
#include <string_view>
#include <cstdint>
#include <string>
#include <vector>

struct input_candidate_t
{
    std::u32string text;
    std::u32string comment;
    size_t input_start = 0u;
    size_t input_end = 0u;
};

struct input_context_t
{
    std::u32string preedit;
    std::vector<std::pair<size_t, size_t>> confirmed_range_list;
    size_t cursor = 0u;
    size_t active_start = 0u;
    size_t active_length = 0u;
    bool underline_active = false;
    size_t selected_candidate = 0u;
    bool highlight_candidate = false;
    std::vector<input_candidate_t> candidate_list;
    size_t page = 0u;
    bool is_last_page = true;
};

struct conversion_segment_t
{
    std::u32string reading;
    std::u32string text;
    uint16_t left = 0u;
    uint16_t right = 0u;
    bool confirmed = false;
    bool edited = false;
};

class kana_decoder
{
    private:
        struct entry_t
        {
            uint32_t reading;
            uint32_t surface;
            uint16_t left;
            uint16_t right;
            int16_t cost;
            uint16_t prediction_offset;
        };

        static constexpr size_t HISTORY_LIMIT = 8u;
        std::vector<entry_t> entry_list;
        std::vector<uint16_t> matrix;
        std::vector<uint8_t> boundary_buffer;
        std::string pool;
        size_t dimension = 0u;
        std::filesystem::path history_path;
        size_t history_count = 0u;
        std::map<std::u32string, std::vector<std::u32string>> history_map;

        void compact_history();
        std::string_view get_string(uint32_t offset) const;
        int32_t get_cost(uint16_t right, uint16_t left) const;
        bool has_boundary(uint16_t right, uint16_t left) const;

    public:
        kana_decoder(const std::filesystem::path &resource_directory, const std::filesystem::path &user_directory);
        std::vector<conversion_segment_t> decode_reading(const std::u32string &reading, size_t limit, std::vector<std::u32string> &candidate_list, uint16_t initial = 0u, uint16_t final = 0u) const;
        void append_homophone(const std::u32string &reading, uint16_t initial, uint16_t final, std::vector<std::u32string> &candidate_list) const;
        void append_prediction(const std::u32string &reading, std::vector<std::u32string> &candidate_list) const;
        void rank_candidate(const std::u32string &reading, std::vector<std::u32string> &candidate_list) const;
        void learn_candidate(const std::u32string &reading, const std::u32string &text);
};