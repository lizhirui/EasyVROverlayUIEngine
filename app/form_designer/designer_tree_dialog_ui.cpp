#include "designer_tree_dialog_ui.h"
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

designer_tree_dialog_ui::designer_tree_dialog_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->listbox_node = std::make_shared<easyvrui::listbox>(std::u32string{U"listbox_node", std::size_t{12u}});
    this->label_name = std::make_shared<easyvrui::label>(std::u32string{U"label_name", std::size_t{10u}});
    this->textbox_name = std::make_shared<easyvrui::textbox>(std::u32string{U"textbox_name", std::size_t{12u}});
    this->label_text = std::make_shared<easyvrui::label>(std::u32string{U"label_text", std::size_t{10u}});
    this->textbox_text = std::make_shared<easyvrui::textbox>(std::u32string{U"textbox_text", std::size_t{12u}});
    this->checkbox_expanded = std::make_shared<easyvrui::checkbox>(U"checkbox_expanded");
    this->label_error = std::make_shared<easyvrui::label>(std::u32string{U"label_error", std::size_t{11u}});
    this->button_left = std::make_shared<easyvrui::button>(std::u32string{U"button_left", std::size_t{11u}});
    this->button_right = std::make_shared<easyvrui::button>(std::u32string{U"button_right", std::size_t{12u}});
    this->button_up = std::make_shared<easyvrui::button>(std::u32string{U"button_up", std::size_t{9u}});
    this->button_down = std::make_shared<easyvrui::button>(std::u32string{U"button_down", std::size_t{11u}});
    this->button_add = std::make_shared<easyvrui::button>(std::u32string{U"button_add", std::size_t{10u}});
    this->button_insert = std::make_shared<easyvrui::button>(std::u32string{U"button_insert", std::size_t{13u}});
    this->button_remove = std::make_shared<easyvrui::button>(std::u32string{U"button_remove", std::size_t{13u}});
    this->button_confirm = std::make_shared<easyvrui::button>(std::u32string{U"button_confirm", std::size_t{14u}});
    this->button_cancel = std::make_shared<easyvrui::button>(std::u32string{U"button_cancel", std::size_t{13u}});
    this->get_control_list().add(this->listbox_node);
    this->get_control_list().add(this->label_name);
    this->get_control_list().add(this->textbox_name);
    this->get_control_list().add(this->label_text);
    this->get_control_list().add(this->textbox_text);
    this->get_control_list().add(this->checkbox_expanded);
    this->get_control_list().add(this->label_error);
    this->get_control_list().add(this->button_left);
    this->get_control_list().add(this->button_right);
    this->get_control_list().add(this->button_up);
    this->get_control_list().add(this->button_down);
    this->get_control_list().add(this->button_add);
    this->get_control_list().add(this->button_insert);
    this->get_control_list().add(this->button_remove);
    this->get_control_list().add(this->button_confirm);
    this->get_control_list().add(this->button_cancel);
    this->set_curvature_adjustable(true);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1040ull, 720ull});
    this->set_resizable(true);
    this->set_show_close_button(true);
    this->set_title(std::u32string{U"Edit collection", std::size_t{15u}});
    this->set_title_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, false, false});
    this->listbox_node->set_clear_selection_on_blank_click(true);
    this->listbox_node->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->listbox_node->set_foreground_color(uint32_t{3521048831u});
    this->listbox_node->set_rect(easyvrui::rectangle_t{36ull, 158ull, 470ull, 400ull});
    this->label_name->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_name->set_foreground_color(uint32_t{3521048831u});
    this->label_name->set_rect(easyvrui::rectangle_t{542ull, 158ull, 108ull, 36ull});
    this->label_name->set_text(U"tag");
    this->textbox_name->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->textbox_name->set_foreground_color(uint32_t{3521048831u});
    this->textbox_name->set_rect(easyvrui::rectangle_t{650ull, 158ull, 330ull, 36ull});
    this->label_text->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_text->set_foreground_color(uint32_t{3521048831u});
    this->label_text->set_rect(easyvrui::rectangle_t{542ull, 254ull, 108ull, 36ull});
    this->label_text->set_text(std::u32string{U"text", std::size_t{4u}});
    this->textbox_text->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->textbox_text->set_foreground_color(uint32_t{3521048831u});
    this->textbox_text->set_rect(easyvrui::rectangle_t{650ull, 254ull, 330ull, 36ull});
    this->checkbox_expanded->set_rect(easyvrui::rectangle_t{650ull, 336ull, 330ull, 36ull});
    this->checkbox_expanded->set_text(U"expanded");
    this->label_error->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_error->set_foreground_color(uint32_t{3521048831u});
    this->label_error->set_rect(easyvrui::rectangle_t{36ull, 656ull, 968ull, 36ull});
    this->button_left->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_left->set_foreground_color(uint32_t{3521048831u});
    this->button_left->set_rect(easyvrui::rectangle_t{36ull, 100ull, 76ull, 42ull});
    this->button_left->set_text(std::u32string{U"\U00002190", std::size_t{1u}});
    this->button_right->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_right->set_foreground_color(uint32_t{3521048831u});
    this->button_right->set_rect(easyvrui::rectangle_t{124ull, 100ull, 76ull, 42ull});
    this->button_right->set_text(std::u32string{U"\U00002192", std::size_t{1u}});
    this->button_up->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_up->set_foreground_color(uint32_t{3521048831u});
    this->button_up->set_rect(easyvrui::rectangle_t{212ull, 100ull, 76ull, 42ull});
    this->button_up->set_text(std::u32string{U"\U00002191", std::size_t{1u}});
    this->button_down->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_down->set_foreground_color(uint32_t{3521048831u});
    this->button_down->set_rect(easyvrui::rectangle_t{300ull, 100ull, 76ull, 42ull});
    this->button_down->set_text(std::u32string{U"\U00002193", std::size_t{1u}});
    this->button_add->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_add->set_foreground_color(uint32_t{3521048831u});
    this->button_add->set_rect(easyvrui::rectangle_t{36ull, 600ull, 128ull, 42ull});
    this->button_add->set_text(std::u32string{U"add", std::size_t{3u}});
    this->button_insert->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_insert->set_foreground_color(uint32_t{3521048831u});
    this->button_insert->set_rect(easyvrui::rectangle_t{176ull, 600ull, 128ull, 42ull});
    this->button_insert->set_text(std::u32string{U"insert", std::size_t{6u}});
    this->button_remove->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_remove->set_foreground_color(uint32_t{3521048831u});
    this->button_remove->set_rect(easyvrui::rectangle_t{316ull, 600ull, 128ull, 42ull});
    this->button_remove->set_text(std::u32string{U"remove", std::size_t{6u}});
    this->button_confirm->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_confirm->set_foreground_color(uint32_t{3521048831u});
    this->button_confirm->set_rect(easyvrui::rectangle_t{736ull, 600ull, 128ull, 42ull});
    this->button_confirm->set_text(std::u32string{U"confirm", std::size_t{7u}});
    this->button_cancel->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_cancel->set_foreground_color(uint32_t{3521048831u});
    this->button_cancel->set_rect(easyvrui::rectangle_t{876ull, 600ull, 128ull, 42ull});
    this->button_cancel->set_text(std::u32string{U"cancel", std::size_t{6u}});
}