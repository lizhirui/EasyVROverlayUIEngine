#include "designer_toolbar_dialog.h"
#include "designer_error.h"
#include "designer_image_dialog.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

void designer_toolbar_dialog::validate_button_list(const vector<design_toolbar_button_t> &value)
{
    set<u32string> name_set;

    for(const auto &entry : value)
    {
        validate_name(entry.name);

        if(!name_set.insert(entry.name).second)
        {
            throw designer_error(U"designer_duplicate_name", "toolbar_button_name_is_unique");
        }

        if(!entry.icon.empty())
        {
            drawing_image::load_ico(decode_base64(convert_u32str_to_str(entry.icon)));
        }
    }
}

vector<design_toolbar_button_t> designer_toolbar_dialog::get_button_list() const
{
    vector<design_toolbar_button_t> result;
    result.reserve(entry_list.size());

    for(const auto &entry : entry_list)
    {
        result.push_back(entry.value);
    }

    validate_button_list(result);
    return result;
}

void designer_toolbar_dialog::refresh_list(int64_t selection)
{
    refreshing = true;
    vector<u32string> text_list;

    for(const auto &entry : entry_list)
    {
        text_list.push_back(entry.value.name + (entry.value.separator ? ((U"  [" + language.get_text(U"property_separator")) + U"]") : u32string{}));
    }

    listbox_button->set_item_list(text_list);
    listbox_button->set_selected_index(selection);

    if(selection >= 0)
    {
        const uint64_t INDEX = static_cast<uint64_t>(selection);
        listbox_button->scroll_into_view(INDEX);
    }

    for(const auto &action : {button_toolbar_add_button, button_toolbar_add_separator, button_remove, button_up, button_down, button_confirm, button_cancel})
    {
        auto name = action->get_name();
        bool action_enabled = true;

        if(name == U"button_remove")
        {
            action_enabled = selection >= 0;
        }
        else if(name == U"button_up")
        {
            action_enabled = selection > 0;
        }
        else if(name == U"button_down")
        {
            action_enabled = (selection >= 0) && ((static_cast<size_t>(selection) + size_t{1u}) < entry_list.size());
        }

        action->set_enabled(action_enabled);
    }

    refreshing = false;
}

void designer_toolbar_dialog::refresh_editor()
{
    refreshing = true;
    int64_t selected = listbox_button->get_selected_index();
    bool valid = (selected >= 0) && (static_cast<size_t>(selected) < entry_list.size());
    editor_edit_id = valid ? entry_list[static_cast<size_t>(selected)].edit_id : 0u;
    const design_toolbar_button_t value = valid ? entry_list[static_cast<size_t>(selected)].value : design_toolbar_button_t{};
    textbox_name->set_text(value.name);
    textbox_tooltip->set_text(value.tooltip_text);
    checkbox_separator->set_checked(value.separator);
    checkbox_enabled->set_checked(valid && value.enabled);
    textbox_name->set_enabled(valid);
    checkbox_separator->set_enabled(valid);
    checkbox_enabled->set_enabled(valid && !value.separator);
    textbox_tooltip->set_enabled(valid && !value.separator);
    button_choose_icon->set_enabled(valid && !value.separator);
    image_icon->set_enabled(valid && !value.separator);
    image_icon->set_source(value.icon.empty() ? shared_ptr<const drawing_image>{} : drawing_image::load_ico(decode_base64(convert_u32str_to_str(value.icon))));
    refreshing = false;
}

void designer_toolbar_dialog::request_editor_refresh()
{
    if(refresh_pending)
    {
        return;
    }

    if(!textbox_name->get_focused() && !textbox_tooltip->get_focused())
    {
        refresh_editor();
        return;
    }

    refresh_pending = true;
    weak_ptr<uint8_t> weak_lifetime = lifetime;

    hide_input_ui([this, weak_lifetime](const json &)
    {
        if(weak_lifetime.expired() || get_closed())
        {
            return;
        }

        refresh_pending = false;
        refresh_editor();
    });
}

void designer_toolbar_dialog::update_entry()
{
    if(refreshing)
    {
        return;
    }

    auto target = ranges::find_if(entry_list, [this](const button_entry_t &entry)
    {
        return entry.edit_id == editor_edit_id;
    });

    if(target == entry_list.end())
    {
        return;
    }

    target->value.name = textbox_name->get_text();
    target->value.tooltip_text = textbox_tooltip->get_text();
    target->value.separator = checkbox_separator->get_checked();
    target->value.enabled = checkbox_enabled->get_checked();
    bool interactive = !target->value.separator;
    checkbox_enabled->set_enabled(interactive);
    textbox_tooltip->set_enabled(interactive);
    button_choose_icon->set_enabled(interactive);
    image_icon->set_enabled(interactive);
    label_error->set_text(U"");
    refresh_list(listbox_button->get_selected_index());
}

void designer_toolbar_dialog::choose_icon()
{
    auto target = ranges::find_if(entry_list, [this](const button_entry_t &entry)
    {
        return entry.edit_id == editor_edit_id;
    });

    if((icon_picker || (target == entry_list.end())) || target->value.separator)
    {
        return;
    }

    auto picker = make_shared<designer_image_dialog>(U"toolbar_icon");
    picker->set_mode(designer_image_dialog_mode_t::icon);
    picker->set_encoded_data(target->value.icon);
    size_t edit_id = target->edit_id;
    weak_ptr<control_base> weak_owner = weak_from_this();
    weak_ptr<designer_image_dialog> weak_picker = picker;

    picker->on_closed += [weak_owner, weak_picker, edit_id](control_base &, event_data_t &)
    {
        auto owner = dynamic_pointer_cast<designer_toolbar_dialog>(weak_owner.lock());
        auto selected = weak_picker.lock();

        if(!owner || !selected)
        {
            return;
        }

        if(owner->icon_picker == selected)
        {
            owner->icon_picker.reset();
        }

        if(owner->get_closed() || !selected->get_accepted())
        {
            return;
        }

        auto entry = ranges::find_if(owner->entry_list, [edit_id](const button_entry_t &value)
        {
            return value.edit_id == edit_id;
        });

        if(entry == owner->entry_list.end())
        {
            return;
        }

        entry->value.icon = selected->get_encoded_data();
        owner->label_error->set_text(U"");
        owner->refresh_editor();
    };

    icon_picker = picker;
    picker->show_dialog(*this);
}

void designer_toolbar_dialog::confirm_edit()
{
    try
    {
        static_cast<void>(get_button_list());
        u32string error;

        if(writer && !writer(*this, error))
        {
            label_error->set_text(error);
            return;
        }

        close("ok");
    }
    catch(const exception &failure)
    {
        label_error->set_text(convert_str_to_u32str(get_error_message(failure)));
    }
}

void designer_toolbar_dialog::execute_action(const u32string &action)
{
    if(get_closed())
    {
        return;
    }

    if(action == U"cancel")
    {
        close();
        return;
    }

    if(action == U"confirm")
    {
        if(confirm_pending)
        {
            return;
        }

        confirm_pending = true;
        weak_ptr<uint8_t> weak_lifetime = lifetime;

        hide_input_ui([this, weak_lifetime](const json &response)
        {
            if(weak_lifetime.expired() || get_closed())
            {
                return;
            }

            confirm_pending = false;

            if(response.value("ok", false))
            {
                confirm_edit();
            }
        });

        return;
    }

    int64_t selected = listbox_button->get_selected_index();

    if((action == U"toolbar_add_button") || (action == U"toolbar_add_separator"))
    {
        button_entry_t entry;
        entry.edit_id = next_edit_id++;
        entry.value.separator = action == U"toolbar_add_separator";
        size_t suffix = entry_list.size();
        set<u32string> name_set;

        for(const auto &item : entry_list)
        {
            name_set.insert(item.value.name);
        }

        do
        {
            suffix++;
            entry.value.name = (entry.value.separator ? U"separator_" : U"button_") + convert_str_to_u32str(to_string(suffix));
        }
        while(name_set.contains(entry.value.name));
        entry_list.push_back(move(entry));
        selected = static_cast<int64_t>(entry_list.size()) - int64_t{1};
    }
    else if((selected >= 0) && (static_cast<size_t>(selected) < entry_list.size()))
    {
        size_t index = static_cast<size_t>(selected);

        if(action == U"remove")
        {
            entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
            selected = min(selected, static_cast<int64_t>(entry_list.size()) - int64_t{1});
        }
        else if((action == U"up") && (index > 0u))
        {
            swap(entry_list[index], entry_list[index - size_t{1u}]);
            selected--;
        }
        else if((action == U"down") && ((index + size_t{1u}) < entry_list.size()))
        {
            swap(entry_list[index], entry_list[index + size_t{1u}]);
            selected++;
        }
    }

    label_error->set_text(U"");
    refresh_list(selected);
    request_editor_refresh();
}

void designer_toolbar_dialog::localize_label(const u32string &name, const u32string &text)
{
    auto &label = dynamic_cast<easyvrui::label &>(get_control_list()[U"label_" + name]);
    label.set_text(text);
}

void designer_toolbar_dialog::bind_action(const u32string &action)
{
    auto item = dynamic_pointer_cast<button>(get_control_list()[U"button_" + action].shared_from_this());
    item->set_text(language.get_text(action));

    item->on_click += [this, action](control_base &, event_data_t &)
    {
        execute_action(action);
    };
}

designer_toolbar_dialog::designer_toolbar_dialog(const u32string &name) : designer_toolbar_dialog_ui(name)
{
    set_title(language.get_text(U"edit_toolbar"));

    listbox_button->on_selection_changed += [this](control_base &, event_data_t &)
    {
        if(!refreshing)
        {
            request_editor_refresh();
        }
    };

    localize_label(U"name", language.get_text(U"property_name"));
    localize_label(U"icon", language.get_text(U"toolbar_icon"));
    button_choose_icon->set_text(language.get_text(U"image_replace"));

    button_choose_icon->on_click += [this](control_base &, event_data_t &)
    {
        choose_icon();
    };

    checkbox_separator->set_text(language.get_text(U"property_separator"));
    checkbox_enabled->set_text(language.get_text(U"property_enabled"));
    localize_label(U"tooltip", language.get_text(U"toolbar_tooltip"));

    for(const auto &field : {textbox_name, textbox_tooltip})
    {
        field->on_text_changed += [this](control_base &, event_data_t &)
        {
            update_entry();
        };
    }

    for(const auto &field : {checkbox_separator, checkbox_enabled})
    {
        field->on_checked_changed += [this](control_base &, event_data_t &)
        {
            update_entry();
        };
    }

    for(const u32string &action : {U"toolbar_add_button", U"toolbar_add_separator", U"remove", U"up", U"down", U"confirm", U"cancel"})
    {
        bind_action(action);
    }

    refresh_list(-1);
    refresh_editor();
}

designer_toolbar_dialog::~designer_toolbar_dialog()
{
    lifetime.reset();
    listbox_button->on_selection_changed.clear();
    textbox_name->on_text_changed.clear();
    textbox_tooltip->on_text_changed.clear();
    checkbox_separator->on_checked_changed.clear();
    checkbox_enabled->on_checked_changed.clear();
    button_choose_icon->on_click.clear();

    for(const auto &action : {button_toolbar_add_button, button_toolbar_add_separator, button_remove, button_up, button_down, button_confirm, button_cancel})
    {
        action->on_click.clear();
    }

    if(icon_picker && !icon_picker->get_closed())
    {
        icon_picker->close();
    }
}

void designer_toolbar_dialog::set_source(const vector<design_toolbar_button_t> &button_list, function<bool(designer_toolbar_dialog &, u32string &)> callback)
{
    validate_button_list(button_list);
    vector<button_entry_t> next_list;
    next_list.reserve(button_list.size());

    for(const auto &value : button_list)
    {
        next_list.push_back(button_entry_t{value, next_edit_id++});
    }

    entry_list = move(next_list);
    writer = move(callback);
    label_error->set_text(U"");
    refresh_list(entry_list.empty() ? -1 : 0);
    refresh_editor();
}