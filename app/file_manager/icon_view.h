#pragma once

#include "easyvr/control/listview.h"
#include "easyvr/event/event_container.h"
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class drawing_image;

namespace easyvr
{
    class render_context;
    struct render_rectangle_t;
}

enum class file_view_mode_t
{
    details,
    list,
    small,
    medium,
    large,
    extra_large,
    tiles,
    content
};

struct icon_view_item_t
{
    uint64_t id = 0u;
    std::u32string name;
    std::u32string type;
    std::u32string detail;
    std::shared_ptr<const drawing_image> icon;
    uint64_t total_byte_count = 0u;
    uint64_t free_byte_count = 0u;
    bool capacity_available = false;
};

class icon_view : public easyvr::listview
{
    private:
        static constexpr double SCROLLBAR_WIDTH = 16.0;
        static constexpr double SCROLLBAR_MINIMUM_THUMB_HEIGHT = 24.0;
        static constexpr double ITEM_PADDING = 8.0;
        static constexpr uint32_t CAPACITY_TRACK_COLOR = 0x39404affu;
        static constexpr uint32_t CAPACITY_FILL_COLOR = 0x59aaffffu;
        static constexpr std::chrono::milliseconds DOUBLE_CLICK_INTERVAL{400};
        std::vector<icon_view_item_t> item_list;
        file_view_mode_t mode = file_view_mode_t::tiles;
        int64_t selected_index = -1;
        int64_t hovered_index = -1;
        int64_t pressed_index = -1;
        int64_t last_click_index = -1;
        uint64_t scroll_offset = 0u;
        std::chrono::steady_clock::time_point last_click_time{};

        double get_cell_width(double content_width) const;
        double get_cell_height() const;
        uint64_t get_column_count(double content_width) const;
        uint64_t get_maximum_scroll_offset(double content_width) const;
        uint64_t get_visible_item_count() const;
        void synchronize_scroll_model();
        int64_t get_item_at(double local_left, double local_top) const;
        void draw_item(easyvr::render_context &context, const easyvr::render_rectangle_t &rectangle, const icon_view_item_t &item, bool selected, bool hovered) const;
        void draw_scrollbar(easyvr::render_context &context, const easyvr::render_rectangle_t &rectangle, double content_width) const;

    protected:
        void process_input(easyvr::event_data_t &event) override;
        void render(easyvr::render_context &context) const override;

    public:
        easyvr::event_container<easyvr::event_data_t &> on_selection_changed;
        easyvr::event_container<easyvr::event_data_t &> on_item_double_click;
        easyvr::event_container<easyvr::event_data_t &> on_scroll_offset_changed;

        explicit icon_view(const std::u32string &name);
        bool is_focusable() const override;
        virtual void set_item_list(std::vector<icon_view_item_t> value);
        virtual void set_mode(file_view_mode_t value);
        virtual int64_t get_selected_index() const;
        virtual uint64_t get_scroll_offset() const;
        virtual uint64_t get_first_visible_index() const;
        virtual uint64_t get_visible_count() const;
        virtual void set_selected_index(int64_t value);
};