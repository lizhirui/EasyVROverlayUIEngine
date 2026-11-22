#include "pinyin_candidate_ui.h"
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

pinyin_candidate_ui::pinyin_candidate_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->blank_label_preedit = std::make_shared<easyvrui::blank>(std::u32string{U"blank_label_preedit", std::size_t{19u}});
    this->button_mode = std::make_shared<easyvrui::button>(std::u32string{U"button_mode", std::size_t{11u}});
    this->button_previous = std::make_shared<easyvrui::button>(std::u32string{U"button_previous", std::size_t{15u}});
    this->button_next = std::make_shared<easyvrui::button>(std::u32string{U"button_next", std::size_t{11u}});
    this->blank_candidate_area = std::make_shared<easyvrui::blank>(std::u32string{U"blank_candidate_area", std::size_t{20u}});
    this->get_control_list().add(this->blank_label_preedit);
    this->get_control_list().add(this->button_mode);
    this->get_control_list().add(this->button_previous);
    this->get_control_list().add(this->button_next);
    this->get_control_list().add(this->blank_candidate_area);
    this->set_background_color(uint32_t{337984511u});
    this->set_curvature_adjustable(false);
    this->set_movable(false);
    this->set_position(easyvrui::vec3_t{0.0, 0.0, 0.0});
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1360ull, 48ull});
    this->set_resizable(false);
    this->set_rotatable(false);
    this->set_scalable(false);
    this->set_show_close_button(false);
    this->set_show_title_bar(false);
    this->set_title(std::u32string{U"EasyVRUI\U000062fc\U000097f3", std::size_t{10u}});
    this->set_tracking_mode_set(std::set<easyvrui::reference_object_t>{});
    this->blank_label_preedit->set_rect(easyvrui::rectangle_t{4ull, 0ull, 920ull, 24ull});
    this->button_mode->set_background_color(uint32_t{472926719u});
    this->button_mode->set_font(easyvrui::font_t{std::u32string{U"Microsoft YaHei UI", std::size_t{18u}}, 18ull, false, false});
    this->button_mode->set_foreground_color(uint32_t{4294967295u});
    this->button_mode->set_rect(easyvrui::rectangle_t{928ull, 0ull, 144ull, 24ull});
    this->button_mode->set_text(std::u32string{U"\U000062fc\U000097f3", std::size_t{2u}});
    this->button_previous->set_background_color(uint32_t{472926719u});
    this->button_previous->set_font(easyvrui::font_t{std::u32string{U"Microsoft YaHei UI", std::size_t{18u}}, 18ull, false, false});
    this->button_previous->set_foreground_color(uint32_t{4294967295u});
    this->button_previous->set_rect(easyvrui::rectangle_t{1072ull, 0ull, 144ull, 24ull});
    this->button_previous->set_text(std::u32string{U"\U00004e0a\U00004e00\U00009875", std::size_t{3u}});
    this->button_next->set_background_color(uint32_t{472926719u});
    this->button_next->set_font(easyvrui::font_t{std::u32string{U"Microsoft YaHei UI", std::size_t{18u}}, 18ull, false, false});
    this->button_next->set_foreground_color(uint32_t{4294967295u});
    this->button_next->set_rect(easyvrui::rectangle_t{1216ull, 0ull, 144ull, 24ull});
    this->button_next->set_text(std::u32string{U"\U00004e0b\U00004e00\U00009875", std::size_t{3u}});
    this->blank_candidate_area->set_rect(easyvrui::rectangle_t{4ull, 24ull, 1352ull, 24ull});
}