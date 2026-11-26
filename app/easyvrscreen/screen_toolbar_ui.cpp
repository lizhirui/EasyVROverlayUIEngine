#include "screen_toolbar_ui.h"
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

screen_toolbar_ui::screen_toolbar_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->panel_toolbar = std::make_shared<easyvrui::panel>(std::u32string{U"panel_toolbar", std::size_t{13u}});
    this->label_monitor = std::make_shared<easyvrui::label>(std::u32string{U"label_monitor", std::size_t{13u}});
    this->checkbox_pointer = std::make_shared<easyvrui::checkbox>(std::u32string{U"checkbox_pointer", std::size_t{16u}});
    this->checkbox_keyboard = std::make_shared<easyvrui::checkbox>(std::u32string{U"checkbox_keyboard", std::size_t{17u}});
    this->checkbox_virtual_keyboard = std::make_shared<easyvrui::checkbox>(std::u32string{U"checkbox_virtual_keyboard", std::size_t{25u}});
    this->checkbox_ime = std::make_shared<easyvrui::checkbox>(std::u32string{U"checkbox_ime", std::size_t{12u}});
    this->label_frame_rate = std::make_shared<easyvrui::label>(std::u32string{U"label_frame_rate", std::size_t{16u}});
    this->button_pin = std::make_shared<easyvrui::button>(std::u32string{U"button_pin", std::size_t{10u}});
    this->button_reset_default = std::make_shared<easyvrui::button>(std::u32string{U"button_reset_default", std::size_t{20u}});
    this->button_exit = std::make_shared<easyvrui::button>(std::u32string{U"button_exit", std::size_t{11u}});
    this->get_control_list().add(this->panel_toolbar);
    this->panel_toolbar->get_control_list().add(this->label_monitor);
    this->panel_toolbar->get_control_list().add(this->checkbox_pointer);
    this->panel_toolbar->get_control_list().add(this->checkbox_keyboard);
    this->panel_toolbar->get_control_list().add(this->checkbox_virtual_keyboard);
    this->panel_toolbar->get_control_list().add(this->checkbox_ime);
    this->panel_toolbar->get_control_list().add(this->label_frame_rate);
    this->panel_toolbar->get_control_list().add(this->button_pin);
    this->panel_toolbar->get_control_list().add(this->button_reset_default);
    this->panel_toolbar->get_control_list().add(this->button_exit);
    this->set_background_color(uint32_t{0u});
    this->set_curvature_adjustable(false);
    this->set_movable(false);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1055ull, 80ull});
    this->set_resizable(false);
    this->set_rotatable(false);
    this->set_scalable(false);
    this->set_show_border(false);
    this->set_show_title_bar(false);
    this->set_startup_position(easyvrui::startup_position_t::none);
    this->set_title(std::u32string{U"EasyVRScreen Controls", std::size_t{21u}});
    this->panel_toolbar->set_background_color(uint32_t{387721448u});
    this->panel_toolbar->set_rect(easyvrui::rectangle_t{0ull, 24ull, 1055ull, 56ull});
    this->label_monitor->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, true, false});
    this->label_monitor->set_foreground_color(uint32_t{4109893631u});
    this->label_monitor->set_rect(easyvrui::rectangle_t{8ull, 8ull, 142ull, 40ull});
    this->label_monitor->set_text(std::u32string{U"#1  2560\U000000d71440", std::size_t{13u}});
    this->checkbox_pointer->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 17ull, false, false});
    this->checkbox_pointer->set_foreground_color(uint32_t{3706057215u});
    this->checkbox_pointer->set_rect(easyvrui::rectangle_t{156ull, 8ull, 94ull, 40ull});
    this->checkbox_pointer->set_text(std::u32string{U"Pointer", std::size_t{7u}});
    this->checkbox_keyboard->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 17ull, false, false});
    this->checkbox_keyboard->set_foreground_color(uint32_t{3706057215u});
    this->checkbox_keyboard->set_rect(easyvrui::rectangle_t{256ull, 8ull, 115ull, 40ull});
    this->checkbox_keyboard->set_text(std::u32string{U"Keyboard", std::size_t{8u}});
    this->checkbox_virtual_keyboard->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 17ull, false, false});
    this->checkbox_virtual_keyboard->set_foreground_color(uint32_t{3706057215u});
    this->checkbox_virtual_keyboard->set_rect(easyvrui::rectangle_t{377ull, 8ull, 168ull, 40ull});
    this->checkbox_virtual_keyboard->set_text(std::u32string{U"Virtual Keyboard", std::size_t{16u}});
    this->checkbox_ime->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 17ull, false, false});
    this->checkbox_ime->set_foreground_color(uint32_t{3706057215u});
    this->checkbox_ime->set_rect(easyvrui::rectangle_t{551ull, 8ull, 73ull, 40ull});
    this->checkbox_ime->set_text(std::u32string{U"IME", std::size_t{3u}});
    this->label_frame_rate->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 16ull, false, false});
    this->label_frame_rate->set_foreground_color(uint32_t{2881807615u});
    this->label_frame_rate->set_multiline(true);
    this->label_frame_rate->set_rect(easyvrui::rectangle_t{630ull, 4ull, 165ull, 48ull});
    this->label_frame_rate->set_text(std::u32string{U"Capture FPS 0\012Render FPS 0", std::size_t{26u}});
    this->button_pin->set_background_color(uint32_t{506018815u});
    this->button_pin->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, true, false});
    this->button_pin->set_foreground_color(uint32_t{4294046719u});
    this->button_pin->set_rect(easyvrui::rectangle_t{801ull, 9ull, 38ull, 38ull});
    this->button_pin->set_tooltip_text(std::u32string{U"Pin", std::size_t{3u}});
    this->button_reset_default->set_background_color(uint32_t{876961279u});
    this->button_reset_default->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, true, false});
    this->button_reset_default->set_foreground_color(uint32_t{4109893631u});
    this->button_reset_default->set_rect(easyvrui::rectangle_t{845ull, 8ull, 158ull, 40ull});
    this->button_reset_default->set_text(std::u32string{U"Restore Defaults", std::size_t{16u}});
    this->button_exit->set_background_color(uint32_t{506018815u});
    this->button_exit->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, true, false});
    this->button_exit->set_foreground_color(uint32_t{4294046719u});
    this->button_exit->set_rect(easyvrui::rectangle_t{1009ull, 9ull, 38ull, 38ull});
    this->button_exit->set_tooltip_text(std::u32string{U"Exit", std::size_t{4u}});
}