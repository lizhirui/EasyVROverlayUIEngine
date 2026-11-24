#include "designer_document_page_ui.h"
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

designer_document_page_ui::designer_document_page_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->scrollpanel_design = std::make_shared<easyvrui::scrollpanel>(std::u32string{U"scrollpanel_design", std::size_t{18u}});
    this->blank_design_surface = std::make_shared<easyvrui::blank>(std::u32string{U"blank_design_surface", std::size_t{20u}});
    this->get_control_list().add(this->scrollpanel_design);
    this->scrollpanel_design->get_control_list().add(this->blank_design_surface);
    this->set_rect(easyvrui::rectangle_t{0ull, 0ull, 600ull, 320ull});
    this->set_show_title_bar(false);
    this->scrollpanel_design->set_rect(easyvrui::rectangle_t{0ull, 0ull, 900ull, 800ull});
    this->blank_design_surface->set_rect(easyvrui::rectangle_t{0ull, 0ull, 1200ull, 1000ull});
}