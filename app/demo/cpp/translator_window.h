#pragma once

#include "easyvr/common/value.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/label.h"
#include "easyvr/control/listbox.h"
#include "easyvr/control/reference_object.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/control/window.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string>

class translator_window : public easyvr::window
{
    private:
        static constexpr easyvr::rectangle_t WINDOW_RECTANGLE{0u, 0u, 640u, 660u};
        static constexpr easyvr::rectangle_t CAPTION_RECTANGLE{22u, 72u, 590u, 28u};
        static constexpr easyvr::rectangle_t TEXT_RECTANGLE{22u, 108u, 596u, 42u};
        static constexpr easyvr::rectangle_t FRAME_LABEL_RECTANGLE{22u, 166u, 150u, 25u};
        static constexpr easyvr::rectangle_t FRAME_SELECTOR_RECTANGLE{200u, 160u, 418u, 40u};
        static constexpr easyvr::rectangle_t ENTRY_RECTANGLE{22u, 220u, 282u, 120u};
        static constexpr easyvr::rectangle_t DIALOG_BUTTON_RECTANGLE{328u, 220u, 290u, 42u};
        static constexpr easyvr::rectangle_t DUPLICATE_BUTTON_RECTANGLE{328u, 276u, 290u, 42u};
        static constexpr easyvr::rectangle_t STATUS_RECTANGLE{22u, 365u, 590u, 28u};
        static constexpr easyvr::rectangle_t TAB_RECTANGLE{22u, 412u, 596u, 220u};
        static constexpr easyvr::rectangle_t UNICODE_RECTANGLE{12u, 12u, 560u, 40u};
        static constexpr easyvr::rectangle_t EDITABLE_RECTANGLE{12u, 70u, 560u, 40u};
        static constexpr easyvr::rectangle_t METER_RECTANGLE{12u, 20u, 560u, 70u};
        static constexpr easyvr::rectangle_t DRAWING_RECTANGLE{12u, 102u, 560u, 78u};
        static constexpr easyvr::rectangle_t SCROLL_LABEL_RECTANGLE{12u, 8u, 560u, 24u};
        static constexpr easyvr::rectangle_t MULTILINE_RECTANGLE{12u, 40u, 560u, 140u};
        static constexpr uint64_t UNICODE_MAXIMUM_LENGTH = 64u;
        static constexpr uint64_t SAMPLE_LINE_COUNT = 40u;
        static constexpr uint64_t TWO_DIGIT_BOUNDARY = 10u;
        static constexpr std::array<easyvr::reference_object_type_t, 5u> FRAME_ORDER{easyvr::reference_object_type_t::world, easyvr::reference_object_type_t::left, easyvr::reference_object_type_t::right, easyvr::reference_object_type_t::head, easyvr::reference_object_type_t::body};
        std::shared_ptr<easyvr::combobox> combobox_frame;
        std::shared_ptr<easyvr::listbox> listbox_entry;
        std::shared_ptr<easyvr::label> label_status;

        std::u32string create_multiline_sample() const;
        std::shared_ptr<easyvr::tabpage> create_text_page();
        std::shared_ptr<easyvr::tabpage> create_custom_page();
        std::shared_ptr<easyvr::tabpage> create_scrolling_page();
        void listbox_entry_selection_changed(easyvr::event_data_t &event);
        void combobox_frame_selection_changed(easyvr::event_data_t &event);

    public:
        explicit translator_window(const std::u32string &name);
        void select_reference_object(const easyvr::reference_object_t &reference);
        void set_status_text(const std::u32string &text);
};