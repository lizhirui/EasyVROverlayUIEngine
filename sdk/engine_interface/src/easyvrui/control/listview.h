#pragma once

#include "grid.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class drawing_image;

namespace easyvrui
{
    struct listview_column_t
    {
        static constexpr uint64_t DEFAULT_WIDTH = grid_column_t::DEFAULT_WIDTH;
        std::u32string text;
        uint64_t width = DEFAULT_WIDTH;
    };

    struct listview_row_t
    {
        uint64_t id = 0u;
        std::vector<std::u32string> cell_list;
        std::shared_ptr<const drawing_image> icon;
    };

    class listview : public grid
    {
        private:
            std::vector<listview_column_t> column_list;
            std::vector<listview_row_t> row_list;

        protected:
            ENGINE_INTERFACE_API std::shared_ptr<const drawing_image> get_row_icon(uint64_t row) const override;

        public:
            event_container<event_data_t &> on_row_list_changed;
            event_container<event_data_t &> on_row_double_click;

            ENGINE_INTERFACE_API explicit listview(const std::u32string &name);
            ENGINE_INTERFACE_API virtual const std::vector<listview_column_t> &get_listview_column_list() const;
            ENGINE_INTERFACE_API virtual void set_column_list(std::vector<listview_column_t> value);
            ENGINE_INTERFACE_API virtual const std::vector<listview_row_t> &get_row_list() const;
            ENGINE_INTERFACE_API virtual void set_row_list(std::vector<listview_row_t> value);
    };
}