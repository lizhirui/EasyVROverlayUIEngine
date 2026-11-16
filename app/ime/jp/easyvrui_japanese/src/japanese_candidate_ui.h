#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class japanese_candidate_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::blank> blank_label_preedit;
        std::shared_ptr<easyvrui::button> button_mode;
        std::shared_ptr<easyvrui::button> button_previous;
        std::shared_ptr<easyvrui::button> button_next;
        std::shared_ptr<easyvrui::blank> blank_candidate_area;

        explicit japanese_candidate_ui(const std::u32string &name = U"japanese_candidate_ui");
};