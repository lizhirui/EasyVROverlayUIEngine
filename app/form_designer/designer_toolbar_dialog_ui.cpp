#include "designer_toolbar_dialog_ui.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

designer_toolbar_dialog_ui::designer_toolbar_dialog_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->listbox_button = std::make_shared<easyvrui::listbox>(std::u32string{U"listbox_button", std::size_t{14u}});
    this->label_name = std::make_shared<easyvrui::label>(std::u32string{U"label_name", std::size_t{10u}});
    this->textbox_name = std::make_shared<easyvrui::textbox>(std::u32string{U"textbox_name", std::size_t{12u}});
    this->label_icon = std::make_shared<easyvrui::label>(std::u32string{U"label_icon", std::size_t{10u}});
    this->image_icon = std::make_shared<easyvrui::image>(std::u32string{U"image_icon", std::size_t{10u}});
    this->button_choose_icon = std::make_shared<easyvrui::button>(std::u32string{U"button_choose_icon", std::size_t{18u}});
    this->checkbox_separator = std::make_shared<easyvrui::checkbox>(std::u32string{U"checkbox_separator", std::size_t{18u}});
    this->checkbox_enabled = std::make_shared<easyvrui::checkbox>(std::u32string{U"checkbox_enabled", std::size_t{16u}});
    this->label_tooltip = std::make_shared<easyvrui::label>(std::u32string{U"label_tooltip", std::size_t{13u}});
    this->textbox_tooltip = std::make_shared<easyvrui::textbox>(std::u32string{U"textbox_tooltip", std::size_t{15u}});
    this->label_error = std::make_shared<easyvrui::label>(std::u32string{U"label_error", std::size_t{11u}});
    this->button_toolbar_add_button = std::make_shared<easyvrui::button>(std::u32string{U"button_toolbar_add_button", std::size_t{25u}});
    this->button_toolbar_add_separator = std::make_shared<easyvrui::button>(std::u32string{U"button_toolbar_add_separator", std::size_t{28u}});
    this->button_remove = std::make_shared<easyvrui::button>(std::u32string{U"button_remove", std::size_t{13u}});
    this->button_up = std::make_shared<easyvrui::button>(std::u32string{U"button_up", std::size_t{9u}});
    this->button_down = std::make_shared<easyvrui::button>(std::u32string{U"button_down", std::size_t{11u}});
    this->button_confirm = std::make_shared<easyvrui::button>(std::u32string{U"button_confirm", std::size_t{14u}});
    this->button_cancel = std::make_shared<easyvrui::button>(std::u32string{U"button_cancel", std::size_t{13u}});
    this->get_control_list().add(this->listbox_button);
    this->get_control_list().add(this->label_name);
    this->get_control_list().add(this->textbox_name);
    this->get_control_list().add(this->label_icon);
    this->get_control_list().add(this->image_icon);
    this->get_control_list().add(this->button_choose_icon);
    this->get_control_list().add(this->checkbox_separator);
    this->get_control_list().add(this->checkbox_enabled);
    this->get_control_list().add(this->label_tooltip);
    this->get_control_list().add(this->textbox_tooltip);
    this->get_control_list().add(this->label_error);
    this->get_control_list().add(this->button_toolbar_add_button);
    this->get_control_list().add(this->button_toolbar_add_separator);
    this->get_control_list().add(this->button_remove);
    this->get_control_list().add(this->button_up);
    this->get_control_list().add(this->button_down);
    this->get_control_list().add(this->button_confirm);
    this->get_control_list().add(this->button_cancel);
    this->set_curvature_adjustable(true);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1040ull, 700ull});
    this->set_resizable(true);
    this->set_show_close_button(true);
    this->set_title(std::u32string{U"Edit toolbar", std::size_t{12u}});
    this->set_title_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, false, false});
    this->listbox_button->set_clear_selection_on_blank_click(true);
    this->listbox_button->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->listbox_button->set_foreground_color(uint32_t{3521048831u});
    this->listbox_button->set_rect(easyvrui::rectangle_t{32ull, 100ull, 360ull, 420ull});
    this->label_name->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_name->set_foreground_color(uint32_t{3521048831u});
    this->label_name->set_rect(easyvrui::rectangle_t{420ull, 100ull, 140ull, 36ull});
    this->label_name->set_text(std::u32string{U"name", std::size_t{4u}});
    this->textbox_name->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->textbox_name->set_foreground_color(uint32_t{3521048831u});
    this->textbox_name->set_rect(easyvrui::rectangle_t{560ull, 100ull, 440ull, 36ull});
    this->label_icon->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_icon->set_foreground_color(uint32_t{3521048831u});
    this->label_icon->set_rect(easyvrui::rectangle_t{420ull, 164ull, 140ull, 36ull});
    this->label_icon->set_text(std::u32string{U"icon", std::size_t{4u}});
    this->image_icon->set_rect(easyvrui::rectangle_t{560ull, 164ull, 120ull, 120ull});
    this->image_icon->set_stretch_mode(std::u32string{U"contain", std::size_t{7u}});
    this->button_choose_icon->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_choose_icon->set_foreground_color(uint32_t{3521048831u});
    this->button_choose_icon->set_rect(easyvrui::rectangle_t{692ull, 164ull, 128ull, 42ull});
    this->button_choose_icon->set_text(std::u32string{U"Replace", std::size_t{7u}});
    this->checkbox_separator->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->checkbox_separator->set_foreground_color(uint32_t{3521048831u});
    this->checkbox_separator->set_rect(easyvrui::rectangle_t{560ull, 310ull, 220ull, 36ull});
    this->checkbox_separator->set_text(std::u32string{U"Separator", std::size_t{9u}});
    this->checkbox_enabled->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->checkbox_enabled->set_foreground_color(uint32_t{3521048831u});
    this->checkbox_enabled->set_rect(easyvrui::rectangle_t{780ull, 310ull, 220ull, 36ull});
    this->checkbox_enabled->set_text(std::u32string{U"Enabled", std::size_t{7u}});
    this->label_tooltip->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_tooltip->set_foreground_color(uint32_t{3521048831u});
    this->label_tooltip->set_rect(easyvrui::rectangle_t{420ull, 370ull, 140ull, 36ull});
    this->label_tooltip->set_text(std::u32string{U"tooltip", std::size_t{7u}});
    this->textbox_tooltip->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->textbox_tooltip->set_foreground_color(uint32_t{3521048831u});
    this->textbox_tooltip->set_multiline(true);
    this->textbox_tooltip->set_rect(easyvrui::rectangle_t{560ull, 370ull, 440ull, 100ull});
    this->label_error->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_error->set_foreground_color(uint32_t{3521048831u});
    this->label_error->set_rect(easyvrui::rectangle_t{32ull, 626ull, 976ull, 42ull});
    this->button_toolbar_add_button->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_toolbar_add_button->set_foreground_color(uint32_t{3521048831u});
    this->button_toolbar_add_button->set_rect(easyvrui::rectangle_t{32ull, 560ull, 128ull, 42ull});
    this->button_toolbar_add_button->set_text(std::u32string{U"toolbar_add_button", std::size_t{18u}});
    this->button_toolbar_add_separator->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_toolbar_add_separator->set_foreground_color(uint32_t{3521048831u});
    this->button_toolbar_add_separator->set_rect(easyvrui::rectangle_t{172ull, 560ull, 128ull, 42ull});
    this->button_toolbar_add_separator->set_text(std::u32string{U"toolbar_add_separator", std::size_t{21u}});
    this->button_remove->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_remove->set_foreground_color(uint32_t{3521048831u});
    this->button_remove->set_rect(easyvrui::rectangle_t{312ull, 560ull, 128ull, 42ull});
    this->button_remove->set_text(std::u32string{U"remove", std::size_t{6u}});
    this->button_up->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_up->set_foreground_color(uint32_t{3521048831u});
    this->button_up->set_rect(easyvrui::rectangle_t{452ull, 560ull, 128ull, 42ull});
    this->button_up->set_text(std::u32string{U"up", std::size_t{2u}});
    this->button_down->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_down->set_foreground_color(uint32_t{3521048831u});
    this->button_down->set_rect(easyvrui::rectangle_t{592ull, 560ull, 128ull, 42ull});
    this->button_down->set_text(std::u32string{U"down", std::size_t{4u}});
    this->button_confirm->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_confirm->set_foreground_color(uint32_t{3521048831u});
    this->button_confirm->set_rect(easyvrui::rectangle_t{732ull, 560ull, 128ull, 42ull});
    this->button_confirm->set_text(std::u32string{U"confirm", std::size_t{7u}});
    this->button_cancel->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_cancel->set_foreground_color(uint32_t{3521048831u});
    this->button_cancel->set_rect(easyvrui::rectangle_t{872ull, 560ull, 128ull, 42ull});
    this->button_cancel->set_text(std::u32string{U"cancel", std::size_t{6u}});
}