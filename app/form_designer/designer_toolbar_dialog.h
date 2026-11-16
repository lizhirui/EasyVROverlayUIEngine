#pragma once

#include "designer_toolbar_dialog_ui.h"
#include "designer_language.h"
#include "document/design_document.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    class button;
    class checkbox;
    class image;
    class label;
    class listbox;
    class textbox;
}

class designer_image_dialog;

class designer_toolbar_dialog : public designer_toolbar_dialog_ui
{
    private:
        struct button_entry_t
        {
            design_toolbar_button_t value;
            size_t edit_id = 0u;
        };

        designer_language language;
        std::shared_ptr<designer_image_dialog> icon_picker;
        std::vector<button_entry_t> entry_list;
        std::function<bool(designer_toolbar_dialog &, std::u32string &)> writer;
        std::shared_ptr<uint8_t> lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        size_t next_edit_id = 1u;
        size_t editor_edit_id = 0u;
        bool refreshing = false;
        bool refresh_pending = false;
        bool confirm_pending = false;

        static void validate_button_list(const std::vector<design_toolbar_button_t> &value);
        virtual void refresh_list(int64_t selection);
        virtual void refresh_editor();
        virtual void request_editor_refresh();
        virtual void update_entry();
        virtual void choose_icon();
        virtual void confirm_edit();
        virtual void execute_action(const std::u32string &action);
        virtual void bind_action(const std::u32string &action);
        virtual void localize_label(const std::u32string &name, const std::u32string &text);

    public:
        explicit designer_toolbar_dialog(const std::u32string &name);
        ~designer_toolbar_dialog() override;
        virtual void set_source(const std::vector<design_toolbar_button_t> &button_list, std::function<bool(designer_toolbar_dialog &, std::u32string &)> callback);
        virtual std::vector<design_toolbar_button_t> get_button_list() const;
};