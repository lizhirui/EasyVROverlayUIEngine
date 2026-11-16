#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class translator_window_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::label> label_caption;
        std::shared_ptr<easyvrui::textbox> textbox_text;
        std::shared_ptr<easyvrui::label> label_frame;
        std::shared_ptr<easyvrui::combobox> combobox_frame;
        std::shared_ptr<easyvrui::listbox> listbox_entry;
        std::shared_ptr<easyvrui::button> button_dialog;
        std::shared_ptr<easyvrui::button> button_duplicate;
        std::shared_ptr<easyvrui::label> label_error;
        std::shared_ptr<easyvrui::tabcontrol> tabcontrol_local;
        std::shared_ptr<easyvrui::tabpage> tabpage_text;
        std::shared_ptr<easyvrui::textbox> textbox_unicode;
        std::shared_ptr<easyvrui::combobox> combobox_editable;
        std::shared_ptr<easyvrui::tabpage> tabpage_custom;
        std::shared_ptr<easyvrui::blank> blank_meter_local;
        std::shared_ptr<easyvrui::blank> blank_drawing_local;
        std::shared_ptr<easyvrui::tabpage> tabpage_scrolling;
        std::shared_ptr<easyvrui::label> label_scrolling;
        std::shared_ptr<easyvrui::textbox> textbox_multiline;
        std::shared_ptr<easyvrui::tabpage> tabpage_input;
        std::shared_ptr<easyvrui::checkbox> checkbox_option;
        std::shared_ptr<easyvrui::radiobutton> radiobutton_first;
        std::shared_ptr<easyvrui::radiobutton> radiobutton_second;
        std::shared_ptr<easyvrui::numericupdown> numericupdown_value;
        std::shared_ptr<easyvrui::slider> slider_value;
        std::shared_ptr<easyvrui::progressbar> progressbar_value;
        std::shared_ptr<easyvrui::tabpage> tabpage_gallery;
        std::shared_ptr<easyvrui::splitter> splitter_view;
        std::shared_ptr<easyvrui::treeview> treeview_view;
        std::shared_ptr<easyvrui::image> image_view;
        std::shared_ptr<easyvrui::panel> panel_gallery;
        std::shared_ptr<easyvrui::scrollpanel> scrollpanel_scrolling;
        std::shared_ptr<easyvrui::label> label_scroll_first;
        std::shared_ptr<easyvrui::label> label_scroll_second;
        std::shared_ptr<easyvrui::tabpage> tabpage_listview;
        std::shared_ptr<easyvrui::listview> listview_sample;
        std::shared_ptr<easyvrui::tabpage> tabpage_screen;
        std::shared_ptr<easyvrui::label> label_screen;
        std::shared_ptr<easyvrui::button> button_screen_viewer;
        std::shared_ptr<easyvrui::tabpage> tabpage_grid;
        std::shared_ptr<easyvrui::label> label_grid_status;
        std::shared_ptr<easyvrui::grid> grid_sample;
        std::shared_ptr<easyvrui::tabpage> tabpage_toolbar;
        std::shared_ptr<easyvrui::toolbar> toolbar_sample;
        std::shared_ptr<easyvrui::toolbar_button> toolbar_button_add;
        std::shared_ptr<easyvrui::toolbar_button> toolbar_button_reset;
        std::shared_ptr<easyvrui::toolbar_button> toolbar_button_unavailable;
        std::shared_ptr<easyvrui::toolbar_button> toolbar_button_separator_line;
        std::shared_ptr<easyvrui::toolbar_button> toolbar_button_color;
        std::shared_ptr<easyvrui::label> label_toolbar_status;
        std::shared_ptr<easyvrui::tooltip> tooltip_status;
        std::shared_ptr<easyvrui::label> label_toolbar_instruction;
        std::shared_ptr<easyvrui::menubar> menubar_main;
        std::shared_ptr<easyvrui::menuitem> menuitem_file;
        std::shared_ptr<easyvrui::menuitem> menuitem_new;
        std::shared_ptr<easyvrui::menuitem> menuitem_settings;
        std::shared_ptr<easyvrui::menuitem> menuitem_screen;
        std::shared_ptr<easyvrui::menuitem> menuitem_file_separator;
        std::shared_ptr<easyvrui::menuitem> menuitem_close;
        std::shared_ptr<easyvrui::menuitem> menuitem_view;
        std::shared_ptr<easyvrui::menuitem> menuitem_grid;
        std::shared_ptr<easyvrui::menuitem> menuitem_selection;
        std::shared_ptr<easyvrui::menuitem> menuitem_multi;
        std::shared_ptr<easyvrui::menuitem> menuitem_row;
        std::shared_ptr<easyvrui::menuitem> menuitem_tools;
        std::shared_ptr<easyvrui::menuitem> menuitem_font;

        explicit translator_window_ui(const std::u32string &name = U"translator_window_ui");
};