#include "screen_window_ui.h"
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

screen_window_ui::screen_window_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->label_display = std::make_shared<easyvrui::label>(std::u32string{U"label_display", std::size_t{13u}});
    this->combobox_display = std::make_shared<easyvrui::combobox>(std::u32string{U"combobox_display", std::size_t{16u}});
    this->label_screen_error = std::make_shared<easyvrui::label>(std::u32string{U"label_screen_error", std::size_t{18u}});
    this->label_frame_rate = std::make_shared<easyvrui::label>(std::u32string{U"label_frame_rate", std::size_t{16u}});
    this->screen_view = std::make_shared<easyvrui::screen>(std::u32string{U"screen_view", std::size_t{11u}});
    this->get_control_list().add(this->label_display);
    this->get_control_list().add(this->combobox_display);
    this->get_control_list().add(this->label_screen_error);
    this->get_control_list().add(this->label_frame_rate);
    this->get_control_list().add(this->screen_view);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 984ull, 680ull});
    this->set_title(std::u32string{U"Screen viewer", std::size_t{13u}});
    this->set_title_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, false, false});
    this->label_display->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, false, false});
    this->label_display->set_rect(easyvrui::rectangle_t{4ull, 12ull, 120ull, 40ull});
    this->label_display->set_text(std::u32string{U"Display", std::size_t{7u}});
    this->combobox_display->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, false, false});
    this->combobox_display->set_rect(easyvrui::rectangle_t{136ull, 10ull, 844ull, 44ull});
    this->combobox_display->set_row_height(uint64_t{32ull});
    this->label_screen_error->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_screen_error->set_rect(easyvrui::rectangle_t{4ull, 70ull, 644ull, 28ull});
    this->label_screen_error->set_visible(false);
    this->label_frame_rate->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->label_frame_rate->set_horizontal_alignment(easyvrui::horizontal_alignment_t::right);
    this->label_frame_rate->set_rect(easyvrui::rectangle_t{660ull, 70ull, 320ull, 28ull});
    this->label_frame_rate->set_text(std::u32string{U"Capture 0.0 / Render 0.0 FPS", std::size_t{28u}});
    this->screen_view->set_accept_keyboard(true);
    this->screen_view->set_accept_pointer(true);
    this->screen_view->set_background_color(uint32_t{255u});
    this->screen_view->set_rect(easyvrui::rectangle_t{4ull, 110ull, 976ull, 558ull});
}