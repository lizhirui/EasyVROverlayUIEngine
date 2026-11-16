#pragma once

#include "easyvrui/control/grid.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class python_render_context;
class drawing_image;

class python_grid_hook
{
    public:
        virtual ~python_grid_hook() = default;
        virtual easyvrui::grid_value_t read_cell_value_base(uint64_t row, uint64_t column) const = 0;
        virtual bool write_cell_value_base(uint64_t row, uint64_t column, const easyvrui::grid_value_t &value, std::u32string &error) = 0;
        virtual std::optional<std::vector<easyvrui::grid_value_t>> get_cell_value_choice_list_base(uint64_t row, uint64_t column) const = 0;
        virtual std::shared_ptr<const drawing_image> get_row_icon_base(uint64_t row) const = 0;
        virtual void render_cell_base(python_render_context &context, const easyvrui::grid_cell_render_t &cell) const = 0;
};