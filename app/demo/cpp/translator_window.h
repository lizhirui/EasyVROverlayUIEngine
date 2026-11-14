#pragma once

#include "easyvr/common/value.h"
#include "easyvr/control/button.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/label.h"
#include "easyvr/control/listbox.h"
#include "easyvr/control/listview.h"
#include "easyvr/control/grid.h"
#include "easyvr/control/menubar.h"
#include "easyvr/control/reference_object.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/control/window.h"
#include "easyvr/dialog/font_dialog.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string>

class translator_window : public easyvr::window
{
    private:
        static constexpr easyvr::rectangle_t WINDOW_RECTANGLE{0u, 0u, 640u, 692u};
        static constexpr easyvr::rectangle_t CAPTION_RECTANGLE{22u, 104u, 590u, 28u};
        static constexpr easyvr::rectangle_t TEXT_RECTANGLE{22u, 140u, 596u, 42u};
        static constexpr easyvr::rectangle_t FRAME_LABEL_RECTANGLE{22u, 198u, 150u, 25u};
        static constexpr easyvr::rectangle_t FRAME_SELECTOR_RECTANGLE{200u, 192u, 418u, 40u};
        static constexpr easyvr::rectangle_t ENTRY_RECTANGLE{22u, 252u, 282u, 120u};
        static constexpr easyvr::rectangle_t DIALOG_BUTTON_RECTANGLE{328u, 252u, 290u, 42u};
        static constexpr easyvr::rectangle_t DUPLICATE_BUTTON_RECTANGLE{328u, 308u, 290u, 42u};
        static constexpr easyvr::rectangle_t STATUS_RECTANGLE{22u, 397u, 590u, 28u};
        static constexpr easyvr::rectangle_t TAB_RECTANGLE{22u, 444u, 596u, 220u};
        static constexpr easyvr::rectangle_t UNICODE_RECTANGLE{12u, 12u, 560u, 40u};
        static constexpr easyvr::rectangle_t EDITABLE_RECTANGLE{12u, 70u, 560u, 40u};
        static constexpr easyvr::rectangle_t METER_RECTANGLE{12u, 20u, 560u, 70u};
        static constexpr easyvr::rectangle_t DRAWING_RECTANGLE{12u, 102u, 560u, 78u};
        static constexpr easyvr::rectangle_t SCROLL_LABEL_RECTANGLE{12u, 8u, 560u, 24u};
        static constexpr easyvr::rectangle_t MULTILINE_RECTANGLE{12u, 40u, 560u, 140u};
        static constexpr easyvr::rectangle_t CHECKBOX_RECTANGLE{12u, 12u, 180u, 36u};
        static constexpr easyvr::rectangle_t RADIO_FIRST_RECTANGLE{205u, 12u, 160u, 36u};
        static constexpr easyvr::rectangle_t RADIO_SECOND_RECTANGLE{375u, 12u, 180u, 36u};
        static constexpr easyvr::rectangle_t NUMERIC_RECTANGLE{12u, 65u, 180u, 42u};
        static constexpr easyvr::rectangle_t SLIDER_RECTANGLE{205u, 65u, 350u, 42u};
        static constexpr easyvr::rectangle_t PROGRESS_RECTANGLE{12u, 130u, 543u, 30u};
        static constexpr easyvr::rectangle_t LISTVIEW_STATUS_RECTANGLE{12u, 8u, 560u, 24u};
        static constexpr easyvr::rectangle_t LISTVIEW_RECTANGLE{12u, 40u, 560u, 142u};
        static constexpr uint64_t LISTVIEW_NAME_COLUMN_WIDTH = 210u;
        static constexpr uint64_t LISTVIEW_TYPE_COLUMN_WIDTH = 150u;
        static constexpr uint64_t LISTVIEW_STATUS_COLUMN_WIDTH = 180u;
        static constexpr easyvr::rectangle_t GALLERY_SPLITTER_RECTANGLE{12u, 8u, 560u, 105u};
        static constexpr easyvr::rectangle_t GALLERY_PANEL_RECTANGLE{12u, 124u, 560u, 65u};
        static constexpr easyvr::rectangle_t GALLERY_SCROLL_RECTANGLE{4u, 4u, 552u, 57u};
        static constexpr uint32_t GALLERY_PANEL_COLOR = 0x274462ffu;
        static constexpr easyvr::rectangle_t GALLERY_TREE_RECTANGLE{0u, 0u, 276u, 105u};
        static constexpr easyvr::rectangle_t GALLERY_IMAGE_RECTANGLE{0u, 0u, 276u, 105u};
        static constexpr easyvr::rectangle_t SCROLL_SAMPLE_RECTANGLE{0u, 0u, 900u, 35u};
        static constexpr easyvr::rectangle_t SCROLL_SECOND_RECTANGLE{0u, 100u, 900u, 35u};
        static constexpr easyvr::rectangle_t SCREEN_LABEL_RECTANGLE{12u, 12u, 560u, 28u};
        static constexpr easyvr::rectangle_t SCREEN_BUTTON_RECTANGLE{12u, 52u, 260u, 46u};
        static constexpr uint64_t SAMPLE_IMAGE_WIDTH = 2u;
        static constexpr uint64_t SAMPLE_IMAGE_HEIGHT = 2u;
        static constexpr uint8_t SAMPLE_IMAGE_BRIGHT_CHANNEL = 255u;
        static constexpr uint8_t SAMPLE_IMAGE_DARK_CHANNEL = 102u;
        static constexpr uint64_t UNICODE_MAXIMUM_LENGTH = 64u;
        static constexpr uint64_t SAMPLE_LINE_COUNT = 40u;
        static constexpr uint64_t TWO_DIGIT_BOUNDARY = 10u;
        static constexpr std::array<easyvr::reference_object_type_t, 5u> FRAME_ORDER{easyvr::reference_object_type_t::world, easyvr::reference_object_type_t::left, easyvr::reference_object_type_t::right, easyvr::reference_object_type_t::head, easyvr::reference_object_type_t::body};
        std::shared_ptr<easyvr::combobox> combobox_frame;
        std::shared_ptr<easyvr::listbox> listbox_entry;
        std::shared_ptr<easyvr::listview> listview_sample;
        std::shared_ptr<easyvr::grid> grid_sample;
        std::shared_ptr<easyvr::label> grid_status;
        int64_t sorted_column = -1;
        bool sort_ascending = true;
        std::shared_ptr<easyvr::label> error_label;
        std::shared_ptr<easyvr::font_dialog> dialog_font;
        std::shared_ptr<easyvr::button> button_dialog;
        std::shared_ptr<easyvr::button> button_duplicate;
        std::shared_ptr<easyvr::button> button_screen_viewer;

        std::u32string create_multiline_sample() const;
        std::shared_ptr<easyvr::tabpage> create_text_page();
        std::shared_ptr<easyvr::tabpage> create_custom_page();
        std::shared_ptr<easyvr::tabpage> create_scrolling_page();
        std::shared_ptr<easyvr::tabpage> create_input_page();
        std::shared_ptr<easyvr::tabpage> create_gallery_page();
        void listview_column_click(easyvr::event_data_t &event);
        std::shared_ptr<easyvr::tabpage> create_listview_page();
        std::shared_ptr<easyvr::tabpage> create_screen_page();
        void populate_grid_sample();
        void grid_edit_changed(easyvr::event_data_t &event);
        void open_font_dialog();
        void menu_item_click(easyvr::event_data_t &event);
        std::shared_ptr<easyvr::tabpage> create_grid_page();
        std::shared_ptr<easyvr::menubar> create_menu();
        void combobox_frame_selection_changed(easyvr::event_data_t &event);

    public:
        explicit translator_window(const std::u32string &name);
        ~translator_window() override;
        virtual void select_reference_object(const easyvr::reference_object_t &reference);
        virtual easyvr::button &get_screen_viewer_button() const;
};