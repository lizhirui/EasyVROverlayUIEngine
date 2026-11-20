#include "task_manager_window_ui.h"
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

task_manager_window_ui::task_manager_window_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->tabcontrol_page = std::make_shared<easyvrui::tabcontrol>(std::u32string{U"tabcontrol_page", std::size_t{15u}});
    this->tabpage_window = std::make_shared<easyvrui::tabpage>(std::u32string{U"tabpage_window", std::size_t{14u}});
    this->listview_window = std::make_shared<easyvrui::listview>(std::u32string{U"listview_window", std::size_t{15u}});
    this->label_window_hint = std::make_shared<easyvrui::label>(std::u32string{U"label_window_hint", std::size_t{17u}});
    this->tabpage_detail = std::make_shared<easyvrui::tabpage>(std::u32string{U"tabpage_detail", std::size_t{14u}});
    this->listview_detail = std::make_shared<easyvrui::listview>(std::u32string{U"listview_detail", std::size_t{15u}});
    this->label_error = std::make_shared<easyvrui::label>(std::u32string{U"label_error", std::size_t{11u}});
    this->button_end = std::make_shared<easyvrui::button>(std::u32string{U"button_end", std::size_t{10u}});
    this->button_refresh = std::make_shared<easyvrui::button>(std::u32string{U"button_refresh", std::size_t{14u}});
    this->get_control_list().add(this->tabcontrol_page);
    this->tabpage_window->set_text(std::u32string{U"Windows", std::size_t{7u}});
    this->tabcontrol_page->get_page_list().add(this->tabpage_window);
    this->tabpage_window->get_control_list().add(this->listview_window);
    this->tabpage_window->get_control_list().add(this->label_window_hint);
    this->tabpage_detail->set_text(std::u32string{U"Details", std::size_t{7u}});
    this->tabcontrol_page->get_page_list().add(this->tabpage_detail);
    this->tabpage_detail->get_control_list().add(this->listview_detail);
    this->get_control_list().add(this->label_error);
    this->get_control_list().add(this->button_end);
    this->get_control_list().add(this->button_refresh);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1000ull, 700ull});
    this->set_title(std::u32string{U"Task Manager", std::size_t{12u}});
    this->tabcontrol_page->set_rect(easyvrui::rectangle_t{24ull, 64ull, 952ull, 478ull});
    this->listview_window->get_column_list().assign({std::make_shared<easyvrui::listview_column>(std::u32string{U"Window", std::size_t{6u}}, 300ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"Application", std::size_t{11u}}, 220ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"PID", std::size_t{3u}}, 90ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"Session", std::size_t{7u}}, 135ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"Visible", std::size_t{7u}}, 130ull)});
    this->listview_window->get_item_list().assign({});
    this->listview_window->set_rect(easyvrui::rectangle_t{16ull, 42ull, 920ull, 350ull});
    this->label_window_hint->set_rect(easyvrui::rectangle_t{16ull, 402ull, 920ull, 32ull});
    this->label_window_hint->set_text(std::u32string{U"Select a window; double-click it to see its process.", std::size_t{52u}});
    this->listview_detail->get_column_list().assign({std::make_shared<easyvrui::listview_column>(std::u32string{U"Application", std::size_t{11u}}, 200ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"CPU", std::size_t{3u}}, 90ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"Memory", std::size_t{6u}}, 170ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"GPU", std::size_t{3u}}, 90ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"Session", std::size_t{7u}}, 145ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"PID", std::size_t{3u}}, 90ull), std::make_shared<easyvrui::listview_column>(std::u32string{U"Windows", std::size_t{7u}}, 105ull)});
    this->listview_detail->get_item_list().assign({});
    this->listview_detail->set_rect(easyvrui::rectangle_t{16ull, 42ull, 920ull, 350ull});
    this->label_error->set_rect(easyvrui::rectangle_t{24ull, 550ull, 952ull, 38ull});
    this->label_error->set_visible(false);
    this->button_end->set_enabled(false);
    this->button_end->set_rect(easyvrui::rectangle_t{24ull, 610ull, 220ull, 48ull});
    this->button_end->set_text(std::u32string{U"End Application", std::size_t{15u}});
    this->button_refresh->set_rect(easyvrui::rectangle_t{756ull, 610ull, 220ull, 48ull});
    this->button_refresh->set_text(std::u32string{U"Refresh", std::size_t{7u}});
}