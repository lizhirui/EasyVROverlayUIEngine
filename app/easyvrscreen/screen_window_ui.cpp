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
    this->screen_display = std::make_shared<easyvrui::screen>(std::u32string{U"screen_display", std::size_t{14u}});
    this->get_control_list().add(this->screen_display);
    this->set_curvature_adjustable(true);
    this->set_movable(true);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1280ull, 720ull});
    this->set_resizable(true);
    this->set_rotatable(true);
    this->set_scalable(true);
    this->set_show_border(true);
    this->set_show_title_bar(false);
    this->set_startup_position(easyvrui::startup_position_t::none);
    this->set_title(std::u32string{U"EasyVRScreen", std::size_t{12u}});
    this->screen_display->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1280ull, 720ull});
}