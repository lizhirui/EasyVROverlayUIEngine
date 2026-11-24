#include "file_manager_window_ui.h"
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

file_manager_window_ui::file_manager_window_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->button_computer = std::make_shared<easyvrui::button>(std::u32string{U"button_computer", std::size_t{15u}});
    this->button_up = std::make_shared<easyvrui::button>(std::u32string{U"button_up", std::size_t{9u}});
    this->textbox_path = std::make_shared<easyvrui::textbox>(std::u32string{U"textbox_path", std::size_t{12u}});
    this->button_go = std::make_shared<easyvrui::button>(std::u32string{U"button_go", std::size_t{9u}});
    this->combobox_view = std::make_shared<easyvrui::combobox>(std::u32string{U"combobox_view", std::size_t{13u}});
    this->listview_navigation = std::make_shared<easyvrui::listview>(std::u32string{U"listview_navigation", std::size_t{19u}});
    this->listview_entry = std::make_shared<easyvrui::listview>(std::u32string{U"listview_entry", std::size_t{14u}});
    this->blank_iconview_entry = std::make_shared<easyvrui::blank>(std::u32string{U"blank_iconview_entry", std::size_t{20u}});
    this->label_error = std::make_shared<easyvrui::label>(std::u32string{U"label_error", std::size_t{11u}});
    this->button_open = std::make_shared<easyvrui::button>(std::u32string{U"button_open", std::size_t{11u}});
    this->button_run_as_administrator = std::make_shared<easyvrui::button>(std::u32string{U"button_run_as_administrator", std::size_t{27u}});
    this->button_refresh = std::make_shared<easyvrui::button>(std::u32string{U"button_refresh", std::size_t{14u}});
    this->get_control_list().add(this->button_computer);
    this->get_control_list().add(this->button_up);
    this->get_control_list().add(this->textbox_path);
    this->get_control_list().add(this->button_go);
    this->get_control_list().add(this->combobox_view);
    this->get_control_list().add(this->listview_navigation);
    this->get_control_list().add(this->listview_entry);
    this->get_control_list().add(this->blank_iconview_entry);
    this->get_control_list().add(this->label_error);
    this->get_control_list().add(this->button_open);
    this->get_control_list().add(this->button_run_as_administrator);
    this->get_control_list().add(this->button_refresh);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1180ull, 692ull});
    this->set_title(std::u32string{U"File Manager - Computer", std::size_t{23u}});
    this->button_computer->set_rect(easyvrui::rectangle_t{12ull, 8ull, 108ull, 40ull});
    this->button_computer->set_text(std::u32string{U"Computer", std::size_t{8u}});
    this->button_up->set_rect(easyvrui::rectangle_t{128ull, 8ull, 108ull, 40ull});
    this->button_up->set_text(std::u32string{U"Up", std::size_t{2u}});
    this->textbox_path->set_rect(easyvrui::rectangle_t{244ull, 8ull, 564ull, 40ull});
    this->button_go->set_rect(easyvrui::rectangle_t{816ull, 8ull, 108ull, 40ull});
    this->button_go->set_text(std::u32string{U"Go", std::size_t{2u}});
    this->combobox_view->get_item_list().assign(std::vector<std::u32string>{std::u32string{U"Details", std::size_t{7u}}, std::u32string{U"List", std::size_t{4u}}, std::u32string{U"Small icons", std::size_t{11u}}, std::u32string{U"Medium icons", std::size_t{12u}}, std::u32string{U"Large icons", std::size_t{11u}}, std::u32string{U"Extra large icons", std::size_t{17u}}, std::u32string{U"Tiles", std::size_t{5u}}, std::u32string{U"Content", std::size_t{7u}}});
    this->combobox_view->set_rect(easyvrui::rectangle_t{932ull, 8ull, 236ull, 40ull});
    this->listview_navigation->get_column_list().assign({std::make_shared<easyvrui::listview_column>(std::u32string{U"Navigation", std::size_t{10u}}, 220ull)});
    this->listview_navigation->get_item_list().assign({});
    this->listview_navigation->set_header_height(uint64_t{32ull});
    this->listview_navigation->set_rect(easyvrui::rectangle_t{12ull, 60ull, 230ull, 564ull});
    this->listview_navigation->set_row_height(uint64_t{40ull});
    this->listview_entry->get_column_list().assign({});
    this->listview_entry->get_item_list().assign({});
    this->listview_entry->set_header_height(uint64_t{32ull});
    this->listview_entry->set_rect(easyvrui::rectangle_t{258ull, 60ull, 910ull, 564ull});
    this->listview_entry->set_row_height(uint64_t{32ull});
    this->blank_iconview_entry->set_rect(easyvrui::rectangle_t{258ull, 60ull, 910ull, 564ull});
    this->label_error->set_rect(easyvrui::rectangle_t{258ull, 636ull, 322ull, 44ull});
    this->label_error->set_visible(false);
    this->button_open->set_rect(easyvrui::rectangle_t{592ull, 636ull, 184ull, 44ull});
    this->button_open->set_text(std::u32string{U"Open", std::size_t{4u}});
    this->button_run_as_administrator->set_rect(easyvrui::rectangle_t{788ull, 636ull, 184ull, 44ull});
    this->button_run_as_administrator->set_text(std::u32string{U"Run as Administrator", std::size_t{20u}});
    this->button_run_as_administrator->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 16ull, false, false});
    this->button_run_as_administrator->set_enabled(false);
    this->button_refresh->set_rect(easyvrui::rectangle_t{984ull, 636ull, 184ull, 44ull});
    this->button_refresh->set_text(std::u32string{U"Refresh", std::size_t{7u}});
}