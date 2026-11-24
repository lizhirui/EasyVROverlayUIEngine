#include "font_dialog_window.h"
#include "easyvrui/common/require.h"
#include "internal/control_access.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "control/button.h"
#include "control/checkbox.h"
#include "control/control_collection.h"
#include "control/label.h"
#include "control/listbox.h"
#include "control/textbox.h"
#include "core/ui_runtime.h"
#include "driver/text/text_engine.h"
#include "localization/language_pack.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>

namespace easyvrui
{
    using namespace std;

    font_t font_dialog_window::resolve_font(const font_t &value)
    {
        auto family = text_engine::get_system_font_family_name(value.family);
        REQUIRE(family.has_value(), error_key_t::font_family_invalid);
        REQUIRE(text_engine::is_font_size_supported(value.size), error_key_t::font_size_invalid);
        font_t result = value;
        result.family = *family;
        return result;
    }

    void font_dialog_window::refresh_preview()
    {
        font_t preview = font;
        preview.size = min(preview.size, PREVIEW_FONT_MAXIMUM);
        double width = get_runtime().measure(preview_label->get_text(), preview);
        double available = static_cast<double>(preview_label->get_rect().width);

        if(width > available)
        {
            preview.size = max(uint64_t{1u}, static_cast<uint64_t>(floor(static_cast<double>(preview.size) * (available / width))));
        }

        preview_label->set_font(preview);
        preview_label->set_visible(true);
        error_label->set_visible(false);
        button_ok->set_enabled(true);
    }

    void font_dialog_window::reveal_font_family()
    {
        auto found = find(family_list.begin(), family_list.end(), font.family);
        family_listbox->set_selected_index((found == family_list.end()) ? int64_t{-1} : static_cast<int64_t>(distance(family_list.begin(), found)));

        if(found == family_list.end())
        {
            return;
        }

        uint64_t index = static_cast<uint64_t>(distance(family_list.begin(), found));
        uint64_t offset = control_access::get_scroll_offset(*(family_listbox));
        uint64_t visible_count = max(uint64_t{1u}, family_listbox->get_rect().height / family_listbox->get_row_height());

        if((index < offset) || ((index - offset) >= visible_count))
        {
            control_access::set_scroll_offset(*(family_listbox), index - min(index, visible_count / uint64_t{2u}));
        }
    }

    bool font_dialog_window::update_font_from_editor()
    {
        if(synchronizing)
        {
            return false;
        }

        auto family = text_engine::get_system_font_family_name(family_textbox->get_text());
        string size_text = convert_u32str_to_str(size_textbox->get_text());
        uint64_t size = 0u;
        auto parsed = from_chars(size_text.data(), size_text.data() + size_text.size(), size);
        bool valid_size = (parsed.ec == errc{}) && (parsed.ptr == (size_text.data() + size_text.size()));
        valid_size = valid_size && text_engine::is_font_size_supported(size);

        if(!family || !valid_size)
        {
            error_label->set_text(language_pack::get_current().get_text(!family ? U"dialog_font_missing" : U"dialog_font_invalid_size"));
            error_label->set_visible(true);
            preview_label->set_visible(false);
            button_ok->set_enabled(false);
            return false;
        }

        font = font_t{*family, size, bold_checkbox->get_checked(), italic_checkbox->get_checked(), underline_checkbox->get_checked(), strikethrough_checkbox->get_checked()};
        synchronizing = true;
        reveal_font_family();
        synchronizing = false;
        refresh_preview();
        return true;
    }

    void font_dialog_window::refresh_editor()
    {
        synchronizing = true;
        family_textbox->set_text(font.family);
        size_textbox->set_text(convert_str_to_u32str(to_string(font.size)));
        bold_checkbox->set_checked(font.bold);
        italic_checkbox->set_checked(font.italic);
        underline_checkbox->set_checked(font.underline);
        strikethrough_checkbox->set_checked(font.strikethrough);
        reveal_font_family();
        synchronizing = false;
        refresh_preview();
    }

    void font_dialog_window::family_listbox_selection_changed()
    {
        if(synchronizing || (family_listbox->get_selected_index() < 0))
        {
            return;
        }

        family_textbox->set_text(family_listbox->get_selected_item());
    }

    void font_dialog_window::editor_key_down(key_event_args_t &event)
    {
        auto key = event.key;

        if(key == U"Enter")
        {
            button_ok_click();
        }
        else if(key == U"Escape")
        {
            button_cancel_click();
        }
    }

    void font_dialog_window::button_ok_click()
    {
        if(!update_font_from_editor())
        {
            return;
        }

        accepted = true;

        if(!complete(dialog_result_t::ok))
        {
            accepted = false;
        }
    }

    void font_dialog_window::button_cancel_click()
    {
        close();
    }

    void font_dialog_window::button_default_click()
    {
        set_font(default_font);
    }

    font_dialog_window::font_dialog_window(const u32string &name) : dialog_window(name)
    {
        auto &language = language_pack::get_current();
        set_title(language.get_text(U"dialog_font_title"));
        set_size(WINDOW_WIDTH, WINDOW_HEIGHT);
        family_list = text_engine::get_system_font_family_list();
        family_textbox = make_shared<textbox>(U"textbox_family");
        family_textbox->set_rect(FAMILY_RECTANGLE);
        get_control_list().add(family_textbox);
        family_listbox = make_shared<listbox>(U"listbox_family");
        family_listbox->set_rect(FAMILY_LIST_RECTANGLE);
        family_listbox->get_item_list().assign(family_list);
        get_control_list().add(family_listbox);
        size_textbox = make_shared<textbox>(U"textbox_size");
        size_textbox->set_rect(SIZE_RECTANGLE);
        get_control_list().add(size_textbox);
        bold_checkbox = make_shared<checkbox>(U"checkbox_bold");
        bold_checkbox->set_rect(BOLD_RECTANGLE);
        bold_checkbox->set_text(language.get_text(U"dialog_font_bold"));
        get_control_list().add(bold_checkbox);
        italic_checkbox = make_shared<checkbox>(U"checkbox_italic");
        italic_checkbox->set_rect(ITALIC_RECTANGLE);
        italic_checkbox->set_text(language.get_text(U"dialog_font_italic"));
        get_control_list().add(italic_checkbox);
        underline_checkbox = make_shared<checkbox>(U"checkbox_underline");
        underline_checkbox->set_rect(UNDERLINE_RECTANGLE);
        underline_checkbox->set_text(language.get_text(U"dialog_font_underline"));
        get_control_list().add(underline_checkbox);
        strikethrough_checkbox = make_shared<checkbox>(U"checkbox_strikethrough");
        strikethrough_checkbox->set_rect(STRIKETHROUGH_RECTANGLE);
        strikethrough_checkbox->set_text(language.get_text(U"dialog_font_strikethrough"));
        get_control_list().add(strikethrough_checkbox);
        preview_label = make_shared<label>(U"label_preview_sample");
        preview_label->set_rect(PREVIEW_RECTANGLE);
        preview_label->set_text(U"AaBbYyZz 0123 汉字 日本語");
        get_control_list().add(preview_label);
        error_label = make_shared<label>(U"label_error");
        error_label->set_rect(ERROR_RECTANGLE);
        error_label->set_visible(false);
        get_control_list().add(error_label);

        auto add_label = [&](const u32string &name, const u32string &key, rectangle_t rectangle)
        {
            auto item = make_shared<label>(name);
            item->set_text(language.get_text(key));
            item->set_rect(rectangle);
            get_control_list().add(item);
        };

        add_label(U"label_family", U"dialog_font_family", FAMILY_LABEL_RECTANGLE);
        add_label(U"label_size", U"dialog_font_size", SIZE_LABEL_RECTANGLE);
        add_label(U"label_preview_caption", U"dialog_font_preview", PREVIEW_LABEL_RECTANGLE);

        auto add_button = [&](const u32string &name, const u32string &key, uint64_t left)
        {
            auto item = make_shared<button>(name);
            item->set_text(language.get_text(key));
            item->set_rect({left, ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
            get_control_list().add(item);
            return item;
        };

        button_default = add_button(U"button_default", U"dialog_font_default", DEFAULT_BUTTON_LEFT);
        button_ok = add_button(U"button_ok", U"dialog_ok", OK_BUTTON_LEFT);
        button_cancel = add_button(U"button_cancel", U"dialog_cancel", CANCEL_BUTTON_LEFT);

        for(auto *item : {family_textbox.get(), size_textbox.get()})
        {
            item->on_text_changed += [this](control_base &, event_args_t &)
            {
                update_font_from_editor();
            };

            item->on_key_down += [this](control_base &, key_event_args_t &event)
            {
                editor_key_down(event);
            };
        }

        for(auto *item : {bold_checkbox.get(), italic_checkbox.get(), underline_checkbox.get(), strikethrough_checkbox.get()})
        {
            item->on_checked_changed += [this](control_base &, event_args_t &)
            {
                update_font_from_editor();
            };
        }

        family_listbox->on_selection_changed += [this](control_base &, event_args_t &)
        {
            family_listbox_selection_changed();
        };

        button_default->on_click += [this](control_base &, event_args_t &)
        {
            button_default_click();
        };

        button_ok->on_click += [this](control_base &, event_args_t &)
        {
            button_ok_click();
        };

        button_cancel->on_click += [this](control_base &, event_args_t &)
        {
            button_cancel_click();
        };

        on_hidden += [this](control_base &, event_args_t &)
        {
            if(get_dialog_result() != dialog_result_t::ok)
            {
                accepted = false;
                font = original_font;
                refresh_editor();
            }
        };

        on_shown += [this](control_base &, event_args_t &)
        {
            accepted = false;
            original_font = font;
        };

        on_closed += [this](control_base &, event_args_t &)
        {
            if(!accepted)
            {
                font = original_font;
                refresh_editor();
            }
        };

        set_font(font);
        default_font = font;
    }

    font_dialog_window::~font_dialog_window()
    {
        on_hidden.clear();
        on_shown.clear();
        on_closed.clear();

        for(auto *item : {family_textbox.get(), size_textbox.get()})
        {
            item->on_text_changed.clear();
            item->on_key_down.clear();
        }

        bold_checkbox->on_checked_changed.clear();
        italic_checkbox->on_checked_changed.clear();
        family_listbox->on_selection_changed.clear();
        button_default->on_click.clear();
        button_ok->on_click.clear();
        button_cancel->on_click.clear();
    }

    const font_t &font_dialog_window::get_font() const
    {
        return font;
    }

    void font_dialog_window::set_font(const font_t &value)
    {
        font = resolve_font(value);
        refresh_editor();
    }

    const font_t &font_dialog_window::get_default_font() const
    {
        return default_font;
    }

    void font_dialog_window::set_default_font(const font_t &value)
    {
        default_font = resolve_font(value);
    }

    bool font_dialog_window::get_accepted() const
    {
        return accepted;
    }

    const vector<u32string> &font_dialog_window::get_font_family_list() const
    {
        return family_list;
    }

    void font_dialog_window::show()
    {
        original_font = font;
        accepted = false;
        dialog_window::show();
    }

    dialog_result_t font_dialog_window::show_dialog(window &owner_window)
    {
        accepted = false;
        original_font = font;
        return dialog_window::show_dialog(owner_window);
    }
}