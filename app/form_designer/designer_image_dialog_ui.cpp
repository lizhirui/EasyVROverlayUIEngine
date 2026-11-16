#include "designer_image_dialog_ui.h"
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

designer_image_dialog_ui::designer_image_dialog_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->image_preview = std::make_shared<easyvrui::image>(std::u32string{U"image_preview", std::size_t{13u}});
    this->label_dimension = std::make_shared<easyvrui::label>(std::u32string{U"label_dimension", std::size_t{15u}});
    this->button_image_replace = std::make_shared<easyvrui::button>(std::u32string{U"button_image_replace", std::size_t{20u}});
    this->button_image_clear = std::make_shared<easyvrui::button>(std::u32string{U"button_image_clear", std::size_t{18u}});
    this->button_icon_default = std::make_shared<easyvrui::button>(std::u32string{U"button_icon_default", std::size_t{19u}});
    this->button_confirm = std::make_shared<easyvrui::button>(std::u32string{U"button_confirm", std::size_t{14u}});
    this->button_cancel = std::make_shared<easyvrui::button>(std::u32string{U"button_cancel", std::size_t{13u}});
    this->get_control_list().add(this->image_preview);
    this->get_control_list().add(this->label_dimension);
    this->get_control_list().add(this->button_image_replace);
    this->get_control_list().add(this->button_image_clear);
    this->get_control_list().add(this->button_icon_default);
    this->get_control_list().add(this->button_confirm);
    this->get_control_list().add(this->button_cancel);
    this->set_curvature_adjustable(true);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 760ull, 500ull});
    this->set_resizable(true);
    this->set_show_close_button(true);
    this->set_title_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, false, false});
    this->image_preview->set_rect(easyvrui::rectangle_t{36ull, 96ull, 256ull, 256ull});
    this->image_preview->set_stretch_mode(std::u32string{U"contain", std::size_t{7u}});
    this->label_dimension->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_dimension->set_foreground_color(uint32_t{3521048831u});
    this->label_dimension->set_rect(easyvrui::rectangle_t{328ull, 96ull, 396ull, 256ull});
    this->button_image_replace->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_image_replace->set_foreground_color(uint32_t{3521048831u});
    this->button_image_replace->set_rect(easyvrui::rectangle_t{36ull, 402ull, 124ull, 44ull});
    this->button_image_replace->set_text(std::u32string{U"image_replace", std::size_t{13u}});
    this->button_image_clear->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_image_clear->set_foreground_color(uint32_t{3521048831u});
    this->button_image_clear->set_rect(easyvrui::rectangle_t{176ull, 402ull, 124ull, 44ull});
    this->button_image_clear->set_text(std::u32string{U"image_clear", std::size_t{11u}});
    this->button_icon_default->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_icon_default->set_foreground_color(uint32_t{3521048831u});
    this->button_icon_default->set_rect(easyvrui::rectangle_t{316ull, 402ull, 124ull, 44ull});
    this->button_icon_default->set_text(std::u32string{U"icon_default", std::size_t{12u}});
    this->button_confirm->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_confirm->set_foreground_color(uint32_t{3521048831u});
    this->button_confirm->set_rect(easyvrui::rectangle_t{456ull, 402ull, 124ull, 44ull});
    this->button_confirm->set_text(std::u32string{U"confirm", std::size_t{7u}});
    this->button_cancel->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->button_cancel->set_foreground_color(uint32_t{3521048831u});
    this->button_cancel->set_rect(easyvrui::rectangle_t{596ull, 402ull, 124ull, 44ull});
    this->button_cancel->set_text(std::u32string{U"cancel", std::size_t{6u}});
}