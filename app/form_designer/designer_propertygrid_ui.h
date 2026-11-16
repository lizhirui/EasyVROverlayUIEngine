#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class designer_propertygrid_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::blank> blank_table;
        std::shared_ptr<easyvrui::tooltip> tooltip_property_error;

        explicit designer_propertygrid_ui(const std::u32string &name = U"designer_propertygrid_ui");
};