#pragma once

#include "engine_interface_api.h"
#include <cstdint>

namespace easyvrui
{
    class render_style
    {
        public:
            static constexpr uint32_t CONTROL_BACKGROUND_COLOR = 0x162738ffu;
            static constexpr uint32_t INPUT_BACKGROUND_COLOR = 0x080f1affu;
            static constexpr uint32_t TEXT_FOREGROUND_COLOR = 0xd1def0ffu;
            static constexpr uint32_t SELECTED_TEXT_FOREGROUND_COLOR = 0xffffffffu;
            static constexpr uint32_t WINDOW_BACKGROUND_COLOR = 0x0d1624ffu;
            static constexpr uint32_t WINDOW_TITLE_BACKGROUND_COLOR = 0x244565ffu;
            static constexpr uint32_t HOVER_OVERLAY_COLOR = 0x469eff55u;
            static constexpr uint32_t FOCUSED_OUTLINE_COLOR = 0x7bc9ffffu;
            static constexpr uint32_t HOVERED_OUTLINE_COLOR = 0x63b4ffffu;
            static constexpr uint32_t NORMAL_OUTLINE_COLOR = 0x45617dffu;
            static constexpr uint32_t SELECTED_ITEM_BACKGROUND_COLOR = 0x316b9affu;
            static constexpr uint32_t HOVERED_ITEM_BACKGROUND_COLOR = 0x5eacff66u;
            static constexpr uint32_t ITEM_LIST_OUTLINE_COLOR = 0x567a9cffu;
            static constexpr uint32_t TEXT_SELECTION_BACKGROUND_COLOR = 0x3679bcddu;
            static constexpr uint32_t CLOSE_BUTTON_HOVER_COLOR = 0xc84e64ffu;
            static constexpr uint32_t WINDOW_OUTLINE_COLOR = 0x5f87a9ffu;
            static constexpr uint32_t BLOCKED_WINDOW_OVERLAY_COLOR = 0x00000088u;
            static constexpr uint32_t COLOR_RGB_MASK = 0xffffff00u;
            static constexpr uint32_t COLOR_ALPHA_MASK = 0x000000ffu;
            static constexpr uint32_t DISABLED_ALPHA_DIVISOR = 2u;
            static constexpr uint64_t DEFAULT_TAB_SIZE = 36u;
            static constexpr uint64_t DEFAULT_ROW_HEIGHT = 32u;
            static constexpr uint64_t DEFAULT_WINDOW_WIDTH = 640u;
            static constexpr uint64_t DEFAULT_WINDOW_HEIGHT = 360u;
            static constexpr uint64_t WINDOW_TITLE_FONT_SIZE = uint64_t{20u};
            static constexpr double LOGICAL_PIXELS_PER_METER = 1000.0;
            static constexpr double DEFAULT_PHYSICAL_SCALE = 1.0;
            static constexpr double NORMAL_OUTLINE_THICKNESS = 1.0;
            static constexpr double FOCUSED_OUTLINE_THICKNESS = 2.0;
            static constexpr double TEXT_HORIZONTAL_PADDING = 10.0;
            static constexpr double BUTTON_HORIZONTAL_PADDING = 6.0;
            static constexpr double COMBOBOX_BUTTON_WIDTH = 48.0;
            static constexpr uint64_t INPUT_BAR_HEIGHT = 48u;
            static constexpr uint64_t INPUT_BAR_MINIMUM_WIDTH = 480u;
            static constexpr uint64_t INPUT_BAR_PADDING = 8u;
            static constexpr uint64_t INPUT_BAR_COLUMN_GAP = 12u;
            static constexpr uint64_t INPUT_BAR_FONT_SIZE = 20u;
            static constexpr uint64_t INPUT_BAR_SWITCH_MINIMUM_WIDTH = 144u;
            static constexpr double COMBOBOX_ARROW_CENTER_OFFSET = 24.0;
            static constexpr double COMBOBOX_ARROW_HORIZONTAL_RADIUS = 8.0;
            static constexpr double COMBOBOX_ARROW_VERTICAL_RADIUS = 4.0;
            static constexpr double COMBOBOX_ARROW_THICKNESS = 3.0;
            static constexpr double TEXTBOX_SCROLL_PADDING = 4.0;
            static constexpr double TEXTBOX_SELECTION_VERTICAL_PADDING = 5.0;
            static constexpr double TEXTBOX_TEXT_TRAILING_PADDING = 2.0;
            static constexpr double TEXTBOX_CARET_VERTICAL_PADDING = 7.0;
            static constexpr double TEXTBOX_CARET_THICKNESS = 2.0;
            static constexpr double TEXTBOX_LINE_HEIGHT_RATIO = 1.4;
            static constexpr double SCROLLBAR_WIDTH = 12.0;
            static constexpr double SCROLLBAR_MINIMUM_THUMB_SIZE = 18.0;
            static constexpr uint32_t SCROLLBAR_TRACK_COLOR = 0x0d1624ffu;
            static constexpr uint32_t SCROLLBAR_THUMB_COLOR = 0x5f87a9ffu;
            static constexpr double WINDOW_TITLE_HEIGHT = 48.0;
            static constexpr double WINDOW_TITLE_LEFT_PADDING = 16.0;
            static constexpr double WINDOW_TITLE_ICON_SIZE = 28.0;
            static constexpr double WINDOW_TITLE_ICON_GAP = 10.0;
            static constexpr double WINDOW_TITLE_RIGHT_PADDING = 56.0;
            static constexpr double WINDOW_CLOSE_BUTTON_WIDTH = 48.0;
            static constexpr double WINDOW_TRACKING_BUTTON_WIDTH = 48.0;
            static constexpr double WINDOW_TRACKING_POPUP_WIDTH = 160.0;
            static constexpr double WINDOW_TRACKING_ROW_HEIGHT = 32.0;
            static constexpr double WINDOW_CLOSE_ICON_NEAR_OFFSET = 15.0;
            static constexpr double WINDOW_CLOSE_ICON_FAR_OFFSET = 33.0;
            static constexpr double WINDOW_CLOSE_ICON_THICKNESS = 3.0;
            static constexpr double WINDOW_RESIZE_OUTER_OFFSET = 6.0;
            static constexpr double WINDOW_RESIZE_LONG_INNER_OFFSET = 22.0;
            static constexpr double WINDOW_RESIZE_SHORT_INNER_OFFSET = 14.0;
            static constexpr double WINDOW_OUTLINE_INSET = 1.0;
            static constexpr double WINDOW_OUTLINE_THICKNESS = 2.0;
            static constexpr uint64_t POPUP_BOTTOM_MARGIN = 24u;
            static constexpr uint64_t POPUP_MAXIMUM_VISIBLE_ITEM_COUNT = 8u;
            static constexpr double WINDOW_RESIZE_HIT_SIZE = 30.0;

            ENGINE_INTERFACE_API static uint32_t get_disabled_color(uint32_t color);
    };
}