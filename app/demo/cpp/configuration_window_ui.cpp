#include "configuration_window_ui.h"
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

configuration_window_ui::configuration_window_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->label_info = std::make_shared<easyvrui::label>(std::u32string{U"label_info", std::size_t{10u}});
    this->textbox_value = std::make_shared<easyvrui::textbox>(std::u32string{U"textbox_value", std::size_t{13u}});
    this->button_ok = std::make_shared<easyvrui::button>(std::u32string{U"button_ok", std::size_t{9u}});
    this->button_cancel = std::make_shared<easyvrui::button>(std::u32string{U"button_cancel", std::size_t{13u}});
    this->get_control_list().add(this->label_info);
    this->get_control_list().add(this->textbox_value);
    this->get_control_list().add(this->button_ok);
    this->get_control_list().add(this->button_cancel);
    this->set_curvature_adjustable(true);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 640ull, 330ull});
    this->set_resizable(true);
    this->set_show_close_button(true);
    this->set_title(std::u32string{U"Modal settings", std::size_t{14u}});
    this->label_info->set_rect(easyvrui::rectangle_t{24ull, 72ull, 590ull, 30ull});
    this->label_info->set_text(std::u32string{U"Only the owner branch is blocked.", std::size_t{33u}});
    this->textbox_value->set_rect(easyvrui::rectangle_t{24ull, 124ull, 590ull, 42ull});
    this->textbox_value->set_text(std::u32string{U"Dialog-local value", std::size_t{18u}});
    this->button_ok->set_rect(easyvrui::rectangle_t{24ull, 220ull, 280ull, 44ull});
    this->button_ok->set_text(std::u32string{U"Apply", std::size_t{5u}});
    this->button_cancel->set_rect(easyvrui::rectangle_t{330ull, 220ull, 280ull, 44ull});
    this->button_cancel->set_text(std::u32string{U"Cancel", std::size_t{6u}});
}