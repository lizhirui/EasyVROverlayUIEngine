#pragma once

#include <easyvrui.h>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

class drawing_image;

namespace easyvrui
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
    bool drive = false;
    std::filesystem::path path;
};

struct icon_view_item_event_args_t
{
    size_t index = 0u;
};

class icon_view : public easyvrui::grid
{
    private:
        friend class file_manager_window;
        static constexpr double SCROLLBAR_WIDTH = 16.0;
        static constexpr double SCROLLBAR_MINIMUM_THUMB_HEIGHT = 24.0;
        static constexpr double ITEM_PADDING = 8.0;
        static constexpr uint32_t CAPACITY_TRACK_COLOR = 0xe6e6e6ffu;
        static constexpr uint32_t CAPACITY_BORDER_COLOR = 0xbcbcbcffu;
        static constexpr uint32_t CAPACITY_FILL_COLOR = 0x0078d7ffu;
        static constexpr uint32_t CAPACITY_LOW_SPACE_COLOR = 0xc42b1cffu;
        static constexpr double LOW_SPACE_FREE_RATIO = 0.1;
        static constexpr double TEXT_LINE_HEIGHT_RATIO = 1.4;
        static constexpr double CAPACITY_BAR_HEIGHT = 14.0;
        static constexpr double CAPACITY_SECTION_GAP = 4.0;
        static constexpr double TILE_REFERENCE_FONT_SIZE = 12.0;
        static constexpr double TILE_WIDTH = 250.0;
        static constexpr double TILE_HEIGHT = 58.0;
        static constexpr double TILE_ICON_LEFT = 5.0;
        static constexpr double TILE_TEXT_LEFT = 56.0;
        static constexpr double TILE_TEXT_RIGHT = 5.0;
        static constexpr double TILE_NAME_TOP = 4.0;
        static constexpr double TILE_TEXT_LINE_HEIGHT = 16.0;
        static constexpr double TILE_CAPACITY_TOP = 21.0;
        static constexpr double TILE_CAPACITY_HEIGHT = 15.0;
        static constexpr double TILE_CAPACITY_TEXT_GAP = 3.0;
        static constexpr uint32_t SMALL_ICON_SIZE = 16u;
        static constexpr uint32_t DETAIL_ICON_SIZE = 24u;
        static constexpr uint32_t MEDIUM_ICON_SIZE = 48u;
        static constexpr uint32_t LARGE_ICON_SIZE = 96u;
        static constexpr uint32_t EXTRA_LARGE_ICON_SIZE = 192u;
        static constexpr std::size_t ITEM_NAME_LINE_COUNT = 2u;
        static constexpr std::chrono::milliseconds DOUBLE_CLICK_INTERVAL{500};
        std::vector<icon_view_item_t> item_list;
        file_view_mode_t mode = file_view_mode_t::tiles;
        int64_t selected_index = -1;
        int64_t hovered_index = -1;
        int64_t pressed_index = -1;
        int64_t last_click_index = -1;
        bool scrollbar_dragging = false;
        double scrollbar_drag_offset = 0.0;
        uint64_t scroll_offset = 0u;
        std::chrono::steady_clock::time_point last_click_time{};
        mutable std::map<std::tuple<std::u32string, double, std::size_t>, std::vector<std::u32string>> label_layout_cache;
        mutable std::optional<std::tuple<easyvrui::font_t, double, file_view_mode_t>> label_layout_signature;

        struct scrollbar_geometry_t
        {
            easyvrui::render_rectangle_t track;
            easyvrui::render_rectangle_t thumb;
            double travel = 0.0;
            uint64_t maximum = 0u;
        };

        scrollbar_geometry_t get_scrollbar_geometry() const;
        double get_tile_scale() const;
        double get_text_line_height() const;
        double get_tile_capacity_top() const;
        double get_cell_width(double content_width) const;
        double get_cell_height() const;
        uint64_t get_column_count(double content_width) const;
        double get_item_width(double content_width) const;
        uint64_t get_maximum_scroll_offset(double content_width) const;
        uint64_t get_visible_item_count() const;
        void synchronize_scroll_model();
        int64_t get_item_at(double local_left, double local_top) const;
        const std::vector<std::u32string> &get_label_line_list(easyvrui::render_context &context, const std::u32string &text, double width, std::size_t line_count) const;
        void draw_label(easyvrui::render_context &context, const std::u32string &text, const easyvrui::render_rectangle_t &rectangle, std::size_t line_count = 1u) const;
        void draw_capacity(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle, const icon_view_item_t &item, double bar_height, double text_gap) const;
        void draw_tile_item(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle, const icon_view_item_t &item) const;
        void draw_item(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle, const icon_view_item_t &item, bool selected, bool hovered) const;
        void draw_scrollbar(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle, double content_width) const;
        bool begin_scrollbar_drag(double local_left, double local_top) override;
        void update_scrollbar_drag(double local_left, double local_top) override;
        void end_scrollbar_drag() override;
        uint64_t find_visible_item_index() const;
        void reveal_item(uint64_t index);

    protected:
        void refresh_layout() override;
        uint64_t get_scroll_offset() const override;
        void process_input(easyvrui::control_input_event_args_t &event) override;
        void render(easyvrui::render_context &context) const override;

    public:
        easyvrui::event_container<easyvrui::event_args_t> on_selection_changed;
        easyvrui::event_container<icon_view_item_event_args_t> on_item_double_click;

        explicit icon_view(const std::u32string &name);
        static uint32_t get_icon_size(file_view_mode_t mode, const easyvrui::font_t &font);
        bool is_focusable() const override;
        virtual void set_item_list(std::vector<icon_view_item_t> value);
        virtual void set_mode(file_view_mode_t value);
        int64_t get_selected_index() const override;
        bool is_blank_at(double local_left, double local_top) const override;
        void clear_selection() override;
        virtual uint64_t get_visible_count() const;
        void set_selected_index(int64_t value) override;
};