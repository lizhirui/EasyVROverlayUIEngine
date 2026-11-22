#pragma once

#include "easyvrui/common/value.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    struct text_line_t
    {
        size_t start;
        size_t end;
        double width;
    };

    void build_text_line_list(const std::u32string &text, bool multiline, std::optional<double> wrap_width, const std::vector<uint64_t> &boundary_list, const std::function<double(const std::u32string &)> &measure, std::vector<text_line_t> &line_list);
    double get_text_alignment_offset(double space, horizontal_alignment_t alignment);
    double get_text_alignment_offset(double space, vertical_alignment_t alignment);
}