#include "designer_propertygrid_ui.h"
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

designer_propertygrid_ui::designer_propertygrid_ui(const std::u32string &name) : easyvrui::window(name)
{
    this->blank_table = std::make_shared<easyvrui::blank>(std::u32string{U"blank_table", std::size_t{11u}});
    this->tooltip_property_error = std::make_shared<easyvrui::tooltip>(std::u32string{U"tooltip_property_error", std::size_t{22u}});
    this->get_control_list().add(this->blank_table);
    this->get_control_list().add(this->tooltip_property_error);
    this->set_show_title_bar(false);
    this->blank_table->set_rect(easyvrui::rectangle_t{0ull, 0ull, 160ull, 40ull});
    this->tooltip_property_error->set_font(easyvrui::font_t{std::u32string{U"Segoe UI", std::size_t{8u}}, 18ull, false, false});
    this->tooltip_property_error->set_foreground_color(uint32_t{3521048831u});
    this->tooltip_property_error->set_visible(false);
}