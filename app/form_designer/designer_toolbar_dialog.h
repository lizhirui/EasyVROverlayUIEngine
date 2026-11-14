#pragma once

#include "designer_language.h"
#include "document/design_document.h"
#include "easyvr/control/window.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvr
{
    class button;
    class checkbox;
    class image;
    class label;
    class listbox;
    class textbox;
}

class designer_image_dialog;

class designer_toolbar_dialog : public easyvr::window
{
    private:
        struct button_entry_t
        {
            design_toolbar_button_t value;
            size_t edit_id = 0u;
        };

        static constexpr uint64_t WINDOW_WIDTH = 1040u;
        static constexpr uint64_t WINDOW_HEIGHT = 700u;
        static constexpr uint64_t MARGIN = 32u;
        static constexpr uint64_t LIST_TOP = 100u;
        static constexpr uint64_t LIST_WIDTH = 360u;
        static constexpr uint64_t LIST_HEIGHT = 420u;
        static constexpr uint64_t LABEL_LEFT = 420u;
        static constexpr uint64_t FIELD_LEFT = 560u;
        static constexpr uint64_t FIELD_WIDTH = 440u;
        static constexpr uint64_t FIELD_HEIGHT = 36u;
        static constexpr uint64_t ICON_TOP = 164u;
        static constexpr uint64_t ICON_SIZE = 120u;
        static constexpr uint64_t OPTION_TOP = 310u;
        static constexpr uint64_t TOOLTIP_TOP = 370u;
        static constexpr uint64_t TOOLTIP_HEIGHT = 100u;
        static constexpr uint64_t ACTION_TOP = 560u;
        static constexpr uint64_t ACTION_WIDTH = 128u;
        static constexpr uint64_t ACTION_GAP = 12u;
        static constexpr uint64_t ACTION_HEIGHT = 42u;
        designer_language language;
        std::shared_ptr<easyvr::listbox> listbox_button;
        std::shared_ptr<easyvr::textbox> textbox_name;
        std::shared_ptr<easyvr::textbox> textbox_tooltip;
        std::shared_ptr<easyvr::checkbox> checkbox_separator;
        std::shared_ptr<easyvr::checkbox> checkbox_enabled;
        std::shared_ptr<easyvr::image> image_icon;
        std::shared_ptr<easyvr::button> button_choose_icon;
        std::shared_ptr<easyvr::label> label_error;
        std::vector<std::shared_ptr<easyvr::button>> action_list;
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
        virtual void create_action(const std::u32string &action, uint64_t index);
        virtual void create_label(const std::u32string &name, const std::u32string &text, uint64_t top);

    public:
        explicit designer_toolbar_dialog(const std::u32string &name);
        ~designer_toolbar_dialog() override;
        virtual void set_source(const std::vector<design_toolbar_button_t> &button_list, std::function<bool(designer_toolbar_dialog &, std::u32string &)> callback);
        virtual std::vector<design_toolbar_button_t> get_button_list() const;
};