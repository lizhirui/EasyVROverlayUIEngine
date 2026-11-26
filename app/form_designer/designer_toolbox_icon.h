#pragma once

#include <easyvrui.h>
#include <array>
#include <span>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class drawing_image;

class designer_toolbox_icon
{
    private:
        enum class primitive_operation_t
        {
            line,
            fill_rectangle,
            outline_rectangle,
            fill_ellipse,
            outline_ellipse
        };

        struct primitive_t
        {
            primitive_operation_t operation;
            easyvrui::render_rectangle_t geometry;
            uint32_t color;
        };

        struct raster_segment_t
        {
            bool rectangle;
            int64_t left;
            int64_t top;
            int64_t right;
            int64_t bottom;
            uint32_t color;
        };

        static constexpr int64_t IMAGE_SIZE = 24;
        static constexpr int64_t PIXEL_CHANNEL_COUNT = 4;
        static constexpr double OUTLINE_THICKNESS = 1.0;
        static constexpr uint32_t INK = 0xdce7f5ffu;
        static constexpr uint32_t ACCENT = 0x6eb9ffffu;
        static constexpr uint32_t BACKGROUND_COLOR = 0x243348ffu;
        static constexpr easyvrui::render_rectangle_t CONTROL_FRAME{1.0, 3.0, 30.0, 18.0};
        static constexpr int64_t ARROW_LEFT = 4;
        static constexpr int64_t ARROW_RIGHT = 19;
        static constexpr int64_t ARROW_TOP = 3;
        static constexpr int64_t ARROW_SHAFT_TOP = 8;
        static constexpr int64_t ARROW_HEAD_BOTTOM = 13;
        static constexpr int64_t ARROW_BOTTOM = 18;
        static constexpr int64_t ARROW_HEAD_LENGTH = 5;
        static constexpr int64_t ZOOM_CIRCLE_CENTER = 9;
        static constexpr int64_t ZOOM_CIRCLE_RADIUS = 7;
        static constexpr int64_t ZOOM_CIRCLE_DEGREE_COUNT = 360;
        static constexpr double HALF_TURN_DEGREE_COUNT = 180.0;
        static constexpr std::array<int64_t, 4u> ZOOM_HANDLE_LINE{14, 14, 21, 21};
        static constexpr std::array<int64_t, 4u> ZOOM_MINUS_LINE{5, 9, 13, 9};
        static constexpr std::array<int64_t, 4u> ZOOM_PLUS_LINE{9, 5, 9, 13};
        static constexpr std::array<int64_t, 4u> ZOOM_RESET_HEAD_LINE{7, 7, 9, 5};
        static constexpr int64_t PREVIEW_LEFT = 5;
        static constexpr int64_t PREVIEW_TOP = 3;
        static constexpr int64_t PREVIEW_BOTTOM = 21;
        static constexpr int64_t PREVIEW_COLUMN_COUNT = 15;
        static constexpr int64_t PREVIEW_HALF_HEIGHT = (PREVIEW_BOTTOM - PREVIEW_TOP) / int64_t{2};
        static constexpr std::array<int64_t, 4u> STOP_RECTANGLE{5, 5, 19, 19};
        static constexpr std::array<primitive_t, 5u> LABEL_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {5.0, 20.0, 12.0, 4.0}, INK}, primitive_t{primitive_operation_t::line, {12.0, 4.0, 19.0, 20.0}, INK}, primitive_t{primitive_operation_t::line, {8.0, 14.0, 16.0, 14.0}, INK}, primitive_t{primitive_operation_t::line, {23.0, 11.0, 29.0, 11.0}, INK}, primitive_t{primitive_operation_t::line, {23.0, 16.0, 29.0, 16.0}, INK}};
        static constexpr std::array<primitive_t, 3u> CHECKBOX_PRIMITIVE_LIST{primitive_t{primitive_operation_t::outline_rectangle, {2.0, 6.0, 12.0, 12.0}, INK}, primitive_t{primitive_operation_t::line, {4.0, 12.0, 7.0, 15.0}, INK}, primitive_t{primitive_operation_t::line, {7.0, 15.0, 12.0, 8.0}, INK}};
        static constexpr std::array<primitive_t, 2u> RADIOBUTTON_PRIMITIVE_LIST{primitive_t{primitive_operation_t::outline_ellipse, {8.0, 12.0, 6.0, 6.0}, INK}, primitive_t{primitive_operation_t::fill_ellipse, {8.0, 12.0, 3.0, 3.0}, ACCENT}};
        static constexpr std::array<primitive_t, 2u> SLIDER_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {2.0, 12.0, 30.0, 12.0}, INK}, primitive_t{primitive_operation_t::fill_rectangle, {18.0, 5.0, 5.0, 14.0}, ACCENT}};
        static constexpr std::array<primitive_t, 2u> BUTTON_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {3.0, 5.0, 29.0, 5.0}, INK}, primitive_t{primitive_operation_t::line, {8.0, 12.0, 24.0, 12.0}, INK}};
        static constexpr std::array<primitive_t, 2u> TEXTBOX_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {5.0, 9.0, 5.0, 16.0}, INK}, primitive_t{primitive_operation_t::line, {8.0, 13.0, 17.0, 13.0}, INK}};
        static constexpr std::array<primitive_t, 5u> CALENDAR_PRIMITIVE_LIST{primitive_t{primitive_operation_t::outline_rectangle, {7.0, 5.0, 18.0, 15.0}, INK}, primitive_t{primitive_operation_t::line, {7.0, 10.0, 25.0, 10.0}, INK}, primitive_t{primitive_operation_t::line, {12.0, 3.0, 12.0, 7.0}, INK}, primitive_t{primitive_operation_t::line, {20.0, 3.0, 20.0, 7.0}, INK}, primitive_t{primitive_operation_t::fill_rectangle, {14.0, 13.0, 4.0, 4.0}, ACCENT}};
        static constexpr std::array<primitive_t, 3u> COMBOBOX_ARROW_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {22.0, 4.0, 22.0, 20.0}, INK}, primitive_t{primitive_operation_t::line, {25.0, 12.0, 27.0, 15.0}, INK}, primitive_t{primitive_operation_t::line, {27.0, 15.0, 29.0, 12.0}, INK}};
        static constexpr std::array<primitive_t, 2u> NUMERICUPDOWN_ARROW_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {25.0, 9.0, 27.0, 6.0}, INK}, primitive_t{primitive_operation_t::line, {27.0, 6.0, 29.0, 9.0}, INK}};
        static constexpr std::array<primitive_t, 1u> PROGRESSBAR_PRIMITIVE_LIST{primitive_t{primitive_operation_t::fill_rectangle, {3.0, 5.0, 18.0, 14.0}, ACCENT}};
        static constexpr std::array<primitive_t, 3u> LIST_PRIMITIVE_LIST{primitive_t{primitive_operation_t::fill_rectangle, {3.0, 5.0, 26.0, 4.0}, ACCENT}, primitive_t{primitive_operation_t::line, {3.0, 13.0, 29.0, 13.0}, INK}, primitive_t{primitive_operation_t::line, {3.0, 17.0, 29.0, 17.0}, INK}};
        static constexpr std::array<primitive_t, 2u> LIST_COLUMN_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {12.0, 4.0, 12.0, 20.0}, INK}, primitive_t{primitive_operation_t::line, {22.0, 4.0, 22.0, 20.0}, INK}};
        static constexpr std::array<primitive_t, 6u> TREEVIEW_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {6.0, 7.0, 6.0, 17.0}, INK}, primitive_t{primitive_operation_t::line, {6.0, 12.0, 13.0, 12.0}, INK}, primitive_t{primitive_operation_t::line, {6.0, 17.0, 13.0, 17.0}, INK}, primitive_t{primitive_operation_t::fill_rectangle, {4.0, 5.0, 5.0, 4.0}, ACCENT}, primitive_t{primitive_operation_t::line, {15.0, 12.0, 27.0, 12.0}, INK}, primitive_t{primitive_operation_t::line, {15.0, 17.0, 27.0, 17.0}, INK}};
        static constexpr std::array<primitive_t, 2u> TABCONTROL_PRIMITIVE_LIST{primitive_t{primitive_operation_t::fill_rectangle, {3.0, 1.0, 10.0, 6.0}, ACCENT}, primitive_t{primitive_operation_t::line, {15.0, 5.0, 25.0, 5.0}, INK}};
        static constexpr std::array<primitive_t, 2u> SCROLLPANEL_PRIMITIVE_LIST{primitive_t{primitive_operation_t::fill_rectangle, {26.0, 5.0, 3.0, 14.0}, ACCENT}, primitive_t{primitive_operation_t::fill_rectangle, {3.0, 17.0, 21.0, 2.0}, INK}};
        static constexpr std::array<primitive_t, 5u> IMAGE_PRIMITIVE_LIST{primitive_t{primitive_operation_t::line, {4.0, 18.0, 12.0, 9.0}, INK}, primitive_t{primitive_operation_t::line, {12.0, 9.0, 19.0, 17.0}, INK}, primitive_t{primitive_operation_t::line, {19.0, 17.0, 24.0, 12.0}, INK}, primitive_t{primitive_operation_t::line, {24.0, 12.0, 29.0, 18.0}, INK}, primitive_t{primitive_operation_t::fill_ellipse, {24.0, 8.0, 2.0, 2.0}, ACCENT}};
        static constexpr std::array<primitive_t, 1u> SCREEN_STAND_PRIMITIVE_LIST{primitive_t{primitive_operation_t::fill_rectangle, {12.0, 21.0, 8.0, 2.0}, INK}};
        static constexpr std::array<primitive_t, 1u> SPLITTER_PRIMITIVE_LIST{primitive_t{primitive_operation_t::fill_rectangle, {14.0, 4.0, 4.0, 16.0}, ACCENT}};
        static constexpr std::array<primitive_t, 1u> PANEL_PRIMITIVE_LIST{primitive_t{primitive_operation_t::outline_rectangle, {4.0, 6.0, 24.0, 12.0}, ACCENT}};
        static constexpr std::array<raster_segment_t, 4u> NEW_FILE_SEGMENT_LIST{raster_segment_t{true, 5, 2, 18, 21, INK}, raster_segment_t{false, 8, 8, 15, 8, ACCENT}, raster_segment_t{false, 8, 12, 15, 12, INK}, raster_segment_t{false, 8, 16, 13, 16, INK}};
        static constexpr std::array<raster_segment_t, 5u> OPEN_FILE_SEGMENT_LIST{raster_segment_t{true, 2, 7, 21, 20, ACCENT}, raster_segment_t{false, 3, 7, 3, 4, INK}, raster_segment_t{false, 3, 4, 10, 4, INK}, raster_segment_t{false, 10, 4, 13, 7, INK}, raster_segment_t{false, 3, 12, 20, 12, INK}};
        static constexpr std::array<raster_segment_t, 4u> SAVE_FILE_SEGMENT_LIST{raster_segment_t{true, 3, 3, 20, 21, ACCENT}, raster_segment_t{true, 7, 3, 16, 9, INK}, raster_segment_t{true, 7, 14, 17, 21, INK}, raster_segment_t{false, 13, 4, 13, 7, INK}};
        static constexpr std::array<raster_segment_t, 4u> COPY_SEGMENT_LIST{raster_segment_t{true, 3, 2, 15, 17, INK}, raster_segment_t{true, 8, 7, 20, 22, ACCENT}, raster_segment_t{false, 11, 12, 17, 12, INK}, raster_segment_t{false, 11, 17, 17, 17, INK}};
        static constexpr std::array<raster_segment_t, 5u> PASTE_SEGMENT_LIST{raster_segment_t{true, 5, 5, 20, 22, INK}, raster_segment_t{true, 9, 2, 16, 7, ACCENT}, raster_segment_t{false, 9, 11, 16, 11, INK}, raster_segment_t{false, 9, 15, 16, 15, INK}, raster_segment_t{false, 9, 19, 15, 19, INK}};
        static constexpr std::array<raster_segment_t, 12u> CUT_SEGMENT_LIST{raster_segment_t{false, 5, 4, 18, 20, ACCENT}, raster_segment_t{false, 18, 4, 5, 20, ACCENT}, raster_segment_t{false, 2, 16, 5, 14, INK}, raster_segment_t{false, 5, 14, 8, 16, INK}, raster_segment_t{false, 8, 16, 8, 20, INK}, raster_segment_t{false, 8, 20, 5, 22, INK}, raster_segment_t{false, 5, 22, 2, 20, INK}, raster_segment_t{false, 2, 20, 2, 16, INK}, raster_segment_t{false, 16, 15, 20, 15, INK}, raster_segment_t{false, 20, 15, 22, 18, INK}, raster_segment_t{false, 22, 18, 20, 22, INK}, raster_segment_t{false, 20, 22, 16, 15, INK}};
        std::vector<uint8_t> pixel_buffer;

        designer_toolbox_icon();
        void draw_pixel(int64_t left, int64_t top, uint32_t color);
        void draw_line(int64_t left, int64_t top, int64_t right, int64_t bottom, uint32_t color);
        void draw_box(int64_t left, int64_t top, int64_t right, int64_t bottom, uint32_t color);
        void draw_raster_list(std::span<const raster_segment_t> segment_list);
        static void render_primitive_list(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle, std::span<const primitive_t> primitive_list);
        void draw_command(const std::u32string &command);

    public:
        enum class symbol_t
        {
            frame,
            label,
            textbox,
            combobox,
            datetime_selector,
            button,
            checkbox,
            radiobutton,
            numericupdown,
            slider,
            progressbar,
            listbox,
            listview,
            treeview,
            grid,
            panel,
            scrollpanel,
            tabcontrol,
            splitter,
            image,
            screen,
            toolbar
        };

        static void render_control(easyvrui::render_context &context, symbol_t type, const easyvrui::render_rectangle_t &rectangle);
        static std::shared_ptr<const drawing_image> create_command_image(const std::u32string &command);
};