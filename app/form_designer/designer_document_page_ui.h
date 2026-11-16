#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class designer_document_page_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::scrollpanel> scrollpanel_design;
        std::shared_ptr<easyvrui::blank> blank_design_surface;

        explicit designer_document_page_ui(const std::u32string &name = U"designer_document_page_ui");
};