#include "designer_table_dialog_ui.h"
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

designer_table_dialog_ui::designer_table_dialog_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->blank_grid_content = std::make_shared<easyvrui::blank>(std::u32string{U"blank_grid_content", std::size_t{18u}});
    this->label_error = std::make_shared<easyvrui::label>(std::u32string{U"label_error", std::size_t{11u}});
    this->button_add = std::make_shared<easyvrui::button>(std::u32string{U"button_add", std::size_t{10u}});
    this->button_remove = std::make_shared<easyvrui::button>(std::u32string{U"button_remove", std::size_t{13u}});
    this->button_up = std::make_shared<easyvrui::button>(std::u32string{U"button_up", std::size_t{9u}});
    this->button_down = std::make_shared<easyvrui::button>(std::u32string{U"button_down", std::size_t{11u}});
    this->button_confirm = std::make_shared<easyvrui::button>(std::u32string{U"button_confirm", std::size_t{14u}});
    this->button_cancel = std::make_shared<easyvrui::button>(std::u32string{U"button_cancel", std::size_t{13u}});
    this->get_control_list().add(this->blank_grid_content);
    this->get_control_list().add(this->label_error);
    this->get_control_list().add(this->button_add);
    this->get_control_list().add(this->button_remove);
    this->get_control_list().add(this->button_up);
    this->get_control_list().add(this->button_down);
    this->get_control_list().add(this->button_confirm);
    this->get_control_list().add(this->button_cancel);
    this->set_curvature_adjustable(true);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1040ull, 690ull});
    this->set_resizable(true);
    this->set_show_close_button(true);
    this->set_title_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, false, false});
    this->blank_grid_content->set_rect(easyvrui::rectangle_t{28ull, 88ull, 984ull, 460ull});
    this->label_error->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_error->set_foreground_color(uint32_t{3521048831u});
    this->label_error->set_rect(easyvrui::rectangle_t{28ull, 620ull, 984ull, 36ull});
    this->button_add->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_add->set_foreground_color(uint32_t{3521048831u});
    this->button_add->set_rect(easyvrui::rectangle_t{28ull, 568ull, 140ull, 42ull});
    this->button_add->set_text(std::u32string{U"add", std::size_t{3u}});
    this->button_remove->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_remove->set_foreground_color(uint32_t{3521048831u});
    this->button_remove->set_rect(easyvrui::rectangle_t{184ull, 568ull, 140ull, 42ull});
    this->button_remove->set_text(std::u32string{U"remove", std::size_t{6u}});
    this->button_up->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_up->set_foreground_color(uint32_t{3521048831u});
    this->button_up->set_rect(easyvrui::rectangle_t{340ull, 568ull, 140ull, 42ull});
    this->button_up->set_text(std::u32string{U"up", std::size_t{2u}});
    this->button_down->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_down->set_foreground_color(uint32_t{3521048831u});
    this->button_down->set_rect(easyvrui::rectangle_t{496ull, 568ull, 140ull, 42ull});
    this->button_down->set_text(std::u32string{U"down", std::size_t{4u}});
    this->button_confirm->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_confirm->set_foreground_color(uint32_t{3521048831u});
    this->button_confirm->set_rect(easyvrui::rectangle_t{652ull, 568ull, 140ull, 42ull});
    this->button_confirm->set_text(std::u32string{U"confirm", std::size_t{7u}});
    this->button_cancel->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_cancel->set_foreground_color(uint32_t{3521048831u});
    this->button_cancel->set_rect(easyvrui::rectangle_t{808ull, 568ull, 140ull, 42ull});
    this->button_cancel->set_text(std::u32string{U"cancel", std::size_t{6u}});
}