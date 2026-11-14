#pragma once

#include "designer_language.h"
#include "easyvr/control/grid.h"
#include "easyvr/control/window.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvr
{
    class label;
}

class designer_table_dialog : public easyvr::window
{
    private:
        static constexpr uint64_t WINDOW_WIDTH = 1040u;
        static constexpr uint64_t WINDOW_HEIGHT = 690u;
        static constexpr uint64_t TABLE_TOP = 88u;
        static constexpr uint64_t TABLE_HEIGHT = 460u;
        static constexpr uint64_t ACTION_TOP = 568u;
        static constexpr uint64_t ACTION_WIDTH = 140u;
        static constexpr uint64_t ACTION_GAP = 16u;
        static constexpr uint64_t MARGIN = 28u;
        designer_language language;
        std::shared_ptr<easyvr::grid> grid_content;
        std::shared_ptr<easyvr::label> label_error;
        std::vector<easyvr::grid_column_t> column_list;
        std::vector<std::vector<easyvr::grid_value_t>> row_list;
        std::function<bool(const std::vector<std::vector<easyvr::grid_value_t>> &, std::u32string &)> writer;

        void refresh_table();
        void execute_action(const std::u32string &action);
        void create_action(const std::u32string &action, uint64_t index);

    public:
        explicit designer_table_dialog(const std::u32string &name);
        ~designer_table_dialog() override;
        virtual void set_source(std::vector<easyvr::grid_column_t> column, std::vector<std::vector<easyvr::grid_value_t>> row, std::function<bool(const std::vector<std::vector<easyvr::grid_value_t>> &, std::u32string &)> callback);
        virtual const std::vector<std::vector<easyvr::grid_value_t>> &get_row_list() const;
};