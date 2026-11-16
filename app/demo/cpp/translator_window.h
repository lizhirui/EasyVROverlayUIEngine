#pragma once

#include "translator_window_ui.h"
#include <easyvrui.h>
#include <array>
#include <cstdint>
#include <memory>
#include <string>

class toolbar_demo_page;

class translator_window : public translator_window_ui
{
    private:
        static constexpr std::array<easyvrui::reference_object_type_t, 5u> FRAME_ORDER{easyvrui::reference_object_type_t::world, easyvrui::reference_object_type_t::left, easyvrui::reference_object_type_t::right, easyvrui::reference_object_type_t::head, easyvrui::reference_object_type_t::body};
        int64_t sorted_column = -1;
        bool sort_ascending = true;
        std::unique_ptr<toolbar_demo_page> toolbar_behavior;

        void replace_blank_control(const std::u32string &name, const std::shared_ptr<easyvrui::control> &item);
        void listview_column_click(easyvrui::event_data_t &event);
        void grid_edit_changed(easyvrui::event_data_t &event);
        void open_font_dialog();
        void menu_item_click(easyvrui::event_data_t &event);
        void combobox_frame_selection_changed(easyvrui::event_data_t &event);

    public:
        explicit translator_window(const std::u32string &name);
        ~translator_window() override;
        virtual void select_reference_object(const easyvrui::reference_object_t &reference);
        virtual easyvrui::button &get_screen_viewer_button() const;
};