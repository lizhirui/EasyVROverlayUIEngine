#include "desktop_window_ui.h"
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

desktop_window_ui::desktop_window_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->label_clock = std::make_shared<easyvrui::label>(std::u32string{U"label_clock", std::size_t{11u}});
    this->label_network = std::make_shared<easyvrui::label>(std::u32string{U"label_network", std::size_t{13u}});
    this->label_heading = std::make_shared<easyvrui::label>(std::u32string{U"label_heading", std::size_t{13u}});
    this->button_add_app = std::make_shared<easyvrui::button>(std::u32string{U"button_add_app", std::size_t{14u}});
    this->button_remove_app = std::make_shared<easyvrui::button>(std::u32string{U"button_remove_app", std::size_t{17u}});
    this->button_run_as_administrator = std::make_shared<easyvrui::button>(std::u32string{U"button_run_as_administrator", std::size_t{27u}});
    this->button_refresh = std::make_shared<easyvrui::button>(std::u32string{U"button_refresh", std::size_t{14u}});
    this->scrollpanel_app = std::make_shared<easyvrui::scrollpanel>(std::u32string{U"scrollpanel_app", std::size_t{15u}});
    this->label_error = std::make_shared<easyvrui::label>(std::u32string{U"label_error", std::size_t{11u}});
    this->get_control_list().add(this->label_clock);
    this->get_control_list().add(this->label_network);
    this->get_control_list().add(this->label_heading);
    this->get_control_list().add(this->button_add_app);
    this->get_control_list().add(this->button_remove_app);
    this->get_control_list().add(this->button_run_as_administrator);
    this->get_control_list().add(this->button_refresh);
    this->get_control_list().add(this->scrollpanel_app);
    this->get_control_list().add(this->label_error);
    this->set_background_color(uint32_t{270216447u});
    this->set_physical_scale(1.0952380952380953);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 800ull, 542ull});
    this->set_show_close_button(true);
    this->set_title(std::u32string{U"EasyVRUI Desktop", std::size_t{16u}});
    this->label_clock->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 20ull, true, false});
    this->label_clock->set_foreground_color(uint32_t{1756889087u});
    this->label_clock->set_rect(easyvrui::rectangle_t{16ull, 8ull, 464ull, 32ull});
    this->label_network->set_foreground_color(uint32_t{2746929407u});
    this->label_network->set_rect(easyvrui::rectangle_t{500ull, 8ull, 284ull, 32ull});
    this->label_heading->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 26ull, true, false});
    this->label_heading->set_rect(easyvrui::rectangle_t{16ull, 48ull, 128ull, 42ull});
    this->label_heading->set_text(std::u32string{U"Apps", std::size_t{4u}});
    this->button_add_app->set_rect(easyvrui::rectangle_t{160ull, 48ull, 144ull, 42ull});
    this->button_add_app->set_text(std::u32string{U"Add app", std::size_t{7u}});
    this->button_remove_app->set_rect(easyvrui::rectangle_t{320ull, 48ull, 144ull, 42ull});
    this->button_remove_app->set_text(std::u32string{U"Remove app", std::size_t{10u}});
    this->button_run_as_administrator->set_rect(easyvrui::rectangle_t{480ull, 48ull, 144ull, 42ull});
    this->button_run_as_administrator->set_text(std::u32string{U"Run as Admin", std::size_t{12u}});
    this->button_refresh->set_rect(easyvrui::rectangle_t{640ull, 48ull, 144ull, 42ull});
    this->button_refresh->set_text(std::u32string{U"Refresh", std::size_t{7u}});
    this->scrollpanel_app->set_background_color(uint32_t{388381439u});
    this->scrollpanel_app->set_horizontal_scrollbar_visible(false);
    this->scrollpanel_app->set_rect(easyvrui::rectangle_t{16ull, 102ull, 768ull, 390ull});
    this->label_error->set_foreground_color(uint32_t{2746929407u});
    this->label_error->set_rect(easyvrui::rectangle_t{16ull, 500ull, 768ull, 32ull});
    this->label_error->set_visible(false);
}