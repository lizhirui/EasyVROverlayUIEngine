#pragma once

#include "designer_table_dialog_ui.h"
#include "designer_language.h"
#include <easyvrui.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    class label;
}

class designer_table_dialog : public designer_table_dialog_ui
{
    private:
        class content_grid;
        designer_language language;
        std::shared_ptr<easyvrui::grid> grid_content;
        std::vector<easyvrui::grid_column_t> column_list;
        std::vector<std::vector<easyvrui::grid_value_t>> row_list;
        std::vector<uint64_t> positive_integer_column_list;
        bool edit_error_pending = false;
        std::shared_ptr<uint8_t> callback_lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        std::function<bool(const std::vector<std::vector<easyvrui::grid_value_t>> &, std::u32string &)> writer;

        void refresh_table();
        bool validate_cell(easyvrui::grid_cell_t cell, const easyvrui::grid_value_t &value, std::u32string &error) const;
        void show_edit_error(const std::u32string &error);
        void execute_action(const std::u32string &action);
        void bind_action(const std::u32string &action);

    public:
        explicit designer_table_dialog(const std::u32string &name);
        ~designer_table_dialog() override;
        virtual void set_source(std::vector<easyvrui::grid_column_t> column, std::vector<std::vector<easyvrui::grid_value_t>> row, std::function<bool(const std::vector<std::vector<easyvrui::grid_value_t>> &, std::u32string &)> callback);
        virtual void set_positive_integer_column_list(std::vector<uint64_t> value);
        virtual const std::vector<std::vector<easyvrui::grid_value_t>> &get_row_list() const;
};