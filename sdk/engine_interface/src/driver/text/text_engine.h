#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class text_engine
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        ENGINE_INTERFACE_API text_engine();
        text_engine(const text_engine &) = delete;
        ENGINE_INTERFACE_API ~text_engine();
        text_engine &operator=(const text_engine &) = delete;
        ENGINE_INTERFACE_API double measure(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic);
        ENGINE_INTERFACE_API uint64_t get_text_index(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic, double x);
        double get_caret_offset(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic, uint64_t position);
        std::vector<std::pair<double, double>> get_selection_span_list(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic, uint64_t start, uint64_t end);
        ENGINE_INTERFACE_API std::vector<uint64_t> get_grapheme_boundary_list(std::u32string_view text);
        ENGINE_INTERFACE_API static std::vector<std::u32string> get_system_font_family_list();
        ENGINE_INTERFACE_API static std::optional<std::u32string> get_system_font_family_name(std::u32string_view family);
        ENGINE_INTERFACE_API static bool is_font_size_supported(uint64_t size);
};