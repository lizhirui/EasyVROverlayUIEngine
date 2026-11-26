#include "designer_menu_dialog.h"
#include "designer_dialog_layout.h"
#include "design_property_map.h"
#include "application_support.h"
#include "designer_error.h"
#include "export/design_schema.h"
#include "designer_image_dialog.h"
#include "document/design_serialization.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

const u32string &designer_menu_dialog::get_entry_type()
{
    return design_schema::get_control_registration(design_schema::get_type_name(designer_node_type_t::menu)).default_child_type;
}

const u32string &designer_menu_dialog::get_field_name(designer_property_role_t role)
{
    return design_schema::get_property_name(get_entry_type(), role);
}

bool designer_menu_dialog::get_entry_flag(const menu_entry_t &entry, const u32string &name, bool fallback)
{
    return entry.node.property_map.contains(name) ? entry.node.property_map.get_property<bool>(name) : fallback;
}

u32string designer_menu_dialog::get_entry_text(const menu_entry_t &entry)
{
    if(get_entry_flag(entry, get_field_name(designer_property_role_t::separator), false))
    {
        return U"-";
    }

    const auto &property_map = entry.node.property_map;
    return property_map.contains(get_field_name(designer_property_role_t::text)) ? property_map.get_property<u32string>(get_field_name(designer_property_role_t::text)) : entry.node.name;
}

void designer_menu_dialog::set_entry_value(menu_entry_t &entry, const u32string &name, design_property_value_t value)
{
    entry.node.property_map.remove(name);
    entry.node.property_map.insert(name, move(value));
}

void designer_menu_dialog::append_source(const design_node_t &node, size_t depth)
{
    for(const auto &child : node.child_list)
    {
        if(child.type != get_entry_type())
        {
            continue;
        }

        menu_entry_t entry{child, depth, next_edit_id++};
        entry.node.child_list.clear();
        entry_list.push_back(move(entry));
        append_source(child, depth + size_t{1u});
    }
}

size_t designer_menu_dialog::get_subtree_end(size_t index) const
{
    size_t end = index + size_t{1u};

    while((end < entry_list.size()) && (entry_list[end].depth > entry_list[index].depth))
    {
        end++;
    }

    return end;
}

size_t designer_menu_dialog::get_previous_sibling(size_t index) const
{
    for(size_t previous = index;previous > 0u;)
    {
        previous--;

        if(entry_list[previous].depth <= entry_list[index].depth)
        {
            return (entry_list[previous].depth == entry_list[index].depth) ? previous : index;
        }
    }

    return index;
}

void designer_menu_dialog::normalize_depth()
{
    size_t maximum_depth = 0u;

    for(auto &entry : entry_list)
    {
        entry.depth = min(entry.depth, maximum_depth);
        maximum_depth = get_entry_flag(entry, get_field_name(designer_property_role_t::separator), false) ? entry.depth : (entry.depth + size_t{1u});
    }
}

void designer_menu_dialog::refresh_action_state()
{
    int64_t selection = listbox_menu->get_selected_index();
    bool selected = (selection >= 0) && (static_cast<size_t>(selection) < entry_list.size());

    for(const auto &action : {button_left, button_right, button_up, button_down, button_add, button_insert, button_remove, button_confirm, button_cancel})
    {
        const auto &name = action->get_name();
        bool action_enabled = true;

        if((name == U"button_remove") || (name == U"button_left"))
        {
            action_enabled = selected && ((name != U"button_left") || (entry_list[static_cast<size_t>(selection)].depth > 0u));
        }
        else if(name == U"button_up")
        {
            action_enabled = selected && (get_previous_sibling(static_cast<size_t>(selection)) < static_cast<size_t>(selection));
        }
        else if(name == U"button_down")
        {
            auto index = static_cast<size_t>(selection);
            auto next = selected ? get_subtree_end(index) : entry_list.size();
            action_enabled = (next < entry_list.size()) && (entry_list[next].depth == entry_list[index].depth);
        }
        else if(name == U"button_right")
        {
            action_enabled = selected && (selection > 0);

            if(action_enabled)
            {
                size_t index = static_cast<size_t>(selection);
                size_t previous = get_previous_sibling(index);
                action_enabled = (previous < index) && !get_entry_flag(entry_list[previous], get_field_name(designer_property_role_t::separator), false);
            }
        }

        action->set_enabled(action_enabled);
    }
}

void designer_menu_dialog::refresh_shortcut(const u32string &value)
{
    for(const auto &modifier : {checkbox_shortcut_ctrl, checkbox_shortcut_alt, checkbox_shortcut_shift, checkbox_shortcut_win})
    {
        modifier->set_checked(false);
    }

    auto get_normalized_token = [](u32string token)
    {
        for(auto &character : token)
        {
            if((character >= U'A') && (character <= U'Z'))
            {
                character += U'a' - U'A';
            }
        }

        return token;
    };

    const vector<u32string> MODIFIER_NAME_LIST{U"Ctrl", U"Control", U"LeftCtrl", U"LeftControl", U"RightCtrl", U"RightControl", U"Alt", U"LeftAlt", U"RightAlt", U"Shift", U"LeftShift", U"RightShift", U"Win", U"Meta", U"LeftWin", U"LeftMeta", U"RightWin", U"RightMeta"};
    u32string base_key;
    size_t start = 0u;

    while(start < value.size())
    {
        size_t end = value.find(U'+', start);
        u32string token = value.substr(start, (end == u32string::npos) ? end : (end - start));

        token.erase(remove_if(token.begin(), token.end(), [](char32_t character)
        {
            return (character == U' ') || (character == U'\t');
        }),
        token.end());
        auto key = parse_keyboard_key(token);

        if(key == keyboard_key_t::unknown)
        {
            for(const auto &name : MODIFIER_NAME_LIST)
            {
                if(get_normalized_token(token) == get_normalized_token(name))
                {
                    key = parse_keyboard_key(name);
                    break;
                }
            }
        }

        if((key == keyboard_key_t::unknown) && (get_normalized_token(token) == U"super"))
        {
            key = keyboard_key_t::meta;
        }

        if(((key == keyboard_key_t::control) || (key == keyboard_key_t::left_control)) || (key == keyboard_key_t::right_control))
        {
            checkbox_shortcut_ctrl->set_checked(true);
        }
        else if(((key == keyboard_key_t::alt) || (key == keyboard_key_t::left_alt)) || (key == keyboard_key_t::right_alt))
        {
            checkbox_shortcut_alt->set_checked(true);
        }
        else if(((key == keyboard_key_t::shift) || (key == keyboard_key_t::left_shift)) || (key == keyboard_key_t::right_shift))
        {
            checkbox_shortcut_shift->set_checked(true);
        }
        else if(((key == keyboard_key_t::meta) || (key == keyboard_key_t::left_meta)) || (key == keyboard_key_t::right_meta))
        {
            checkbox_shortcut_win->set_checked(true);
        }
        else
        {
            base_key = token;
        }

        if(end == u32string::npos)
        {
            break;
        }

        start = end + size_t{1u};
    }

    auto key_list = shortcut_key_list;
    int64_t selection = 0;

    if(!base_key.empty())
    {
        auto key_type = parse_keyboard_key(base_key);

        for(size_t index = 1u;index < key_list.size();index++)
        {
            if((get_normalized_token(key_list[index]) == get_normalized_token(base_key)) || ((key_type != keyboard_key_t::unknown) && (parse_keyboard_key(key_list[index]) == key_type)))
            {
                selection = static_cast<int64_t>(index);
                break;
            }
        }

        if(selection == 0)
        {
            selection = static_cast<int64_t>(key_list.size());
            key_list.push_back(base_key);
        }
    }

    combobox_shortcut->get_item_list().assign(key_list);
    combobox_shortcut->set_selected_index(selection);
}

void designer_menu_dialog::shortcut_value_changed(bool clear_modifier)
{
    if(refreshing)
    {
        return;
    }

    auto target = ranges::find_if(entry_list, [this](const menu_entry_t &entry)
    {
        return entry.edit_id == editor_edit_id;
    });

    if(target == entry_list.end())
    {
        return;
    }

    u32string value;
    int64_t selected = combobox_shortcut->get_selected_index();

    if(selected > 0)
    {
        for(const auto &modifier : {checkbox_shortcut_ctrl, checkbox_shortcut_alt, checkbox_shortcut_shift, checkbox_shortcut_win})
        {
            if(modifier->get_checked())
            {
                value += modifier->get_text() + U"+";
            }
        }

        value += combobox_shortcut->get_item_list().get_item(static_cast<size_t>(selected));
    }
    else if(clear_modifier)
    {
        refreshing = true;

        for(const auto &modifier : {checkbox_shortcut_ctrl, checkbox_shortcut_alt, checkbox_shortcut_shift, checkbox_shortcut_win})
        {
            modifier->set_checked(false);
        }

        refreshing = false;
    }

    auto &property_map = target->node.property_map;

    if(property_map.contains(get_field_name(designer_property_role_t::shortcut)) ? (property_map.get_property<u32string>(get_field_name(designer_property_role_t::shortcut)) == value) : value.empty())
    {
        return;
    }

    textbox_value_changed(get_field_name(designer_property_role_t::shortcut), value);
}

void designer_menu_dialog::create_shortcut_editor()
{
    dynamic_cast<label &>(get_control_list()[U"label_shortcut"]).set_text(language.get_text(U"property_shortcut"));
    dynamic_cast<label &>(get_control_list()[U"label_shortcut_key"]).set_text(language.get_text(U"shortcut_key"));
    shortcut_key_list = combobox_shortcut->get_item_list().get_item_list();
    shortcut_key_list.front() = language.get_text(U"shortcut_none");

    for(const auto &modifier : {checkbox_shortcut_ctrl, checkbox_shortcut_alt, checkbox_shortcut_shift, checkbox_shortcut_win})
    {
        modifier->on_checked_changed += [this](control_base &, event_args_t &)
        {
            shortcut_value_changed(false);
        };
    }

    combobox_shortcut->on_selection_changed += [this](control_base &, event_args_t &)
    {
        shortcut_value_changed(true);
    };
}

void designer_menu_dialog::refresh_icon()
{
    auto entry = ranges::find_if(entry_list, [this](const menu_entry_t &value)
    {
        return value.edit_id == editor_edit_id;
    });

    bool valid = entry != entry_list.end();
    bool icon_enabled = valid && !get_entry_flag(*entry, get_field_name(designer_property_role_t::separator), false);
    button_choose_icon->set_enabled(icon_enabled);
    image_icon->set_enabled(icon_enabled);
    u32string data = (valid && entry->node.property_map.contains(get_field_name(designer_property_role_t::asset))) ? entry->node.property_map.get_property<u32string>(get_field_name(designer_property_role_t::asset)) : u32string{};
    image_icon->set_source(data.empty() ? shared_ptr<const drawing_image>{} : drawing_image::load_ico(form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(data))));
}

void designer_menu_dialog::choose_icon()
{
    auto entry = ranges::find_if(entry_list, [this](const menu_entry_t &value)
    {
        return value.edit_id == editor_edit_id;
    });

    if((entry == entry_list.end()) || get_entry_flag(*entry, get_field_name(designer_property_role_t::separator), false))
    {
        return;
    }

    auto picker = make_shared<designer_image_dialog>(U"menu_icon");
    picker->set_mode(designer_image_dialog_mode_t::icon);
    picker->set_encoded_data(entry->node.property_map.contains(get_field_name(designer_property_role_t::asset)) ? entry->node.property_map.get_property<u32string>(get_field_name(designer_property_role_t::asset)) : u32string{});
    size_t edit_id = entry->edit_id;
    auto retained = shared_from_this();

    if((picker->show_dialog(*this) != easyvrui::dialog_result_t::ok) || get_closed())
    {
        return;
    }

    auto target = ranges::find_if(entry_list, [edit_id](const menu_entry_t &value)
    {
        return value.edit_id == edit_id;
    });

    if(target == entry_list.end())
    {
        return;
    }

    set_entry_value(*target, get_field_name(designer_property_role_t::asset), picker->get_encoded_data());
    refresh_icon();
}

void designer_menu_dialog::refresh_editor()
{
    refreshing = true;
    int64_t selected = listbox_menu->get_selected_index();
    bool valid = (selected >= 0) && (static_cast<size_t>(selected) < entry_list.size());
    editor_edit_id = valid ? entry_list[static_cast<size_t>(selected)].edit_id : 0u;

    for(const auto &field : {textbox_name, textbox_text})
    {
        field->set_enabled(valid);
    }

    if(valid)
    {
        const auto &entry = entry_list[static_cast<size_t>(selected)];
        textbox_name->set_text(entry.node.name);
        textbox_text->set_text(get_entry_text(entry));
        refresh_shortcut(entry.node.property_map.contains(get_field_name(designer_property_role_t::shortcut)) ? entry.node.property_map.get_property<u32string>(get_field_name(designer_property_role_t::shortcut)) : u32string{});
    }
    else
    {
        textbox_name->set_text(U"");
        textbox_text->set_text(U"");
        refresh_shortcut(U"");
    }

    combobox_shortcut->set_enabled(valid);

    for(const auto &modifier : {checkbox_shortcut_ctrl, checkbox_shortcut_alt, checkbox_shortcut_shift, checkbox_shortcut_win})
    {
        modifier->set_enabled(valid);
    }

    for(const auto &option : {combobox_checkable, combobox_checked, combobox_enabled, combobox_visible})
    {
        const u32string name = option->get_name().substr(u32string(U"combobox_").size());
        const auto &default_value = design_schema::get_default_property_map(get_entry_type());
        bool fallback = default_value.contains(name) && default_value.get_property<bool>(name);
        option->set_enabled(valid && ((name != U"checked") || get_entry_flag(entry_list[static_cast<size_t>(selected)], U"checkable", false)));
        option->set_selected_index(valid ? (get_entry_flag(entry_list[static_cast<size_t>(selected)], name, fallback) ? 1 : 0) : -1);
    }

    refresh_icon();
    refreshing = false;
    refresh_action_state();
}

void designer_menu_dialog::refresh_list(int64_t selection)
{
    refreshing = true;
    vector<u32string> text_list;

    for(const auto &entry : entry_list)
    {
        u32string text(entry.depth * INDENT_WIDTH, U'.');
        text += get_entry_text(entry);

        if(entry.node.property_map.contains(get_field_name(designer_property_role_t::shortcut)))
        {
            const auto &shortcut = entry.node.property_map.get_property<u32string>(get_field_name(designer_property_role_t::shortcut));

            if(!shortcut.empty())
            {
                text += U"    " + shortcut;
            }
        }

        text_list.push_back(move(text));
    }

    listbox_menu->get_item_list().assign(text_list);
    listbox_menu->set_selected_index(selection);
    refreshing = false;
    refresh_action_state();
}

void designer_menu_dialog::textbox_value_changed(const u32string &name, const u32string &value)
{
    int64_t selected = listbox_menu->get_selected_index();

    auto target = ranges::find_if(entry_list, [this](const menu_entry_t &entry)
    {
        return entry.edit_id == editor_edit_id;
    });

    if(refreshing || (target == entry_list.end()))
    {
        return;
    }

    auto &entry = *target;

    if(name == get_field_name(designer_property_role_t::identity))
    {
        entry.node.name = value;
    }
    else
    {
        set_entry_value(entry, name, value);

        if(name == get_field_name(designer_property_role_t::text))
        {
            set_entry_value(entry, get_field_name(designer_property_role_t::separator), value == U"-");
            normalize_depth();
            refresh_icon();
        }
    }

    refresh_list(selected);
}

shared_ptr<textbox> designer_menu_dialog::bind_textbox(const u32string &name)
{
    auto textbox_value = dynamic_pointer_cast<textbox>(get_control_list()[U"textbox_" + name].shared_from_this());

    textbox_value->on_text_changed += [this, name, field = textbox_value.get()](control_base &, event_args_t &)
    {
        textbox_value_changed(name, field->get_text());
    };

    return textbox_value;
}

void designer_menu_dialog::bind_option(const u32string &name)
{
    auto combobox_value = dynamic_pointer_cast<combobox>(get_control_list()[U"combobox_" + name].shared_from_this());

    combobox_value->on_selection_changed += [this](control_base &source, event_args_t &)
    {
        combobox_value_changed(dynamic_cast<combobox &>(source));
    };
}

u32string designer_menu_dialog::get_entry_validation_error() const
{
    vector<size_t> parent_stack;
    set<pair<size_t, u32string>> name_set;

    for(size_t index = 0u;index < entry_list.size();index++)
    {
        const auto &entry = entry_list[index];

        if(entry.node.name.empty() || (entry.node.name.find(U'\0') != u32string::npos))
        {
            return U"designer_invalid_name";
        }

        if(entry.depth > parent_stack.size())
        {
            return U"designer_tree";
        }

        parent_stack.resize(entry.depth);
        size_t parent_index = parent_stack.empty() ? entry_list.size() : parent_stack.back();

        if(!name_set.emplace(parent_index, entry.node.name).second)
        {
            return U"designer_duplicate_name";
        }

        if(!parent_stack.empty() && get_entry_flag(entry_list[parent_index], get_field_name(designer_property_role_t::separator), false))
        {
            return U"designer_tree";
        }

        if(get_entry_flag(entry, U"checked", false) && !get_entry_flag(entry, U"checkable", false))
        {
            return U"designer_property_value";
        }

        parent_stack.push_back(index);
    }

    return {};
}

void designer_menu_dialog::validate_entry_list() const
{
    auto error = get_entry_validation_error();

    if(!error.empty())
    {
        throw designer_error(error, "menu entry structure and name are valid");
    }

    for(const auto &entry : entry_list)
    {
        auto asset = get_field_name(designer_property_role_t::asset);

        if(entry.node.property_map.contains(asset))
        {
            const auto &encoded_icon = entry.node.property_map.get_property<u32string>(asset);

            if(!encoded_icon.empty())
            {
                static_cast<void>(drawing_image::load_ico(form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(encoded_icon))));
            }
        }
    }
}

void designer_menu_dialog::request_editor_refresh()
{
    if(editor_refresh_pending)
    {
        return;
    }

    bool has_editor_focus = false;

    for(const auto &field : {textbox_name, textbox_text})
    {
        has_editor_focus = has_editor_focus || field->get_focused();
    }

    if(!has_editor_focus)
    {
        refresh_editor();
        return;
    }

    editor_refresh_pending = true;
    weak_ptr<uint8_t> weak_lifetime = lifetime;

    hide_input_ui([this, weak_lifetime](bool)
    {
        if(weak_lifetime.expired() || get_closed())
        {
            return;
        }

        editor_refresh_pending = false;
        refresh_editor();
    });
}

void designer_menu_dialog::confirm_edit()
{
    try
    {
        auto reason = get_entry_validation_error();

        if(!reason.empty())
        {
            messagebox(language.get_text(reason), language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error, dialog_result_t::none, this);
            return;
        }

        validate_entry_list();
        u32string error;

        if(writer && !writer(*this, error))
        {
            messagebox(error, language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error, dialog_result_t::none, this);
            return;
        }

        set_dialog_result(easyvrui::dialog_result_t::ok);
    }
    catch(const exception &failure)
    {
        messagebox(language.get_error_text(failure), language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error, dialog_result_t::none, this);
    }
}

void designer_menu_dialog::execute_action(const u32string &action)
{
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

        hide_input_ui([this, weak_lifetime](bool succeeded)
        {
            if(weak_lifetime.expired() || get_closed())
            {
                return;
            }

            confirm_pending = false;

            if(succeeded)
            {
                confirm_edit();
            }
        });

        return;
    }

    int64_t selected = listbox_menu->get_selected_index();

    if((action == U"add") || (action == U"insert"))
    {
        size_t index = entry_list.size();
        menu_entry_t entry;
        entry.edit_id = next_edit_id++;
        size_t suffix = entry_list.size();
        set<u32string> name_set;

        if(selected >= 0)
        {
            index = static_cast<size_t>(selected);
            entry.depth = entry_list[index].depth;

            if(action == U"add")
            {
                do
                {
                    index = get_subtree_end(index);
                }
                while((index < entry_list.size()) && (entry_list[index].depth == entry.depth));
            }
        }

        for(const auto &item : entry_list)
        {
            name_set.insert(item.node.name);
        }

        do
        {
            suffix++;
            entry.node.name = U"menuitem_" + form_designer_support::convert_str_to_u32str(to_string(suffix));
        }
        while(name_set.contains(entry.node.name));
        entry.node.type = get_entry_type();
        entry.node.collection_name = U"control_list";
        set_entry_value(entry, get_field_name(designer_property_role_t::text), entry.node.name);
        entry_list.insert(entry_list.begin() + static_cast<ptrdiff_t>(index), move(entry));
        selected = static_cast<int64_t>(index);
    }
    else if((selected >= 0) && (static_cast<size_t>(selected) < entry_list.size()))
    {
        size_t index = static_cast<size_t>(selected);
        size_t end = get_subtree_end(index);

        if(action == U"remove")
        {
            for(size_t child = index + size_t{1u};child < end;child++)
            {
                entry_list[child].depth--;
            }

            entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
            selected = min(selected, static_cast<int64_t>(entry_list.size()) - int64_t{1});
        }
        else if(action == U"up")
        {
            size_t previous = get_previous_sibling(index);
            rotate(entry_list.begin() + static_cast<ptrdiff_t>(previous), entry_list.begin() + static_cast<ptrdiff_t>(index), entry_list.begin() + static_cast<ptrdiff_t>(end));
            selected = static_cast<int64_t>(previous);
        }
        else if((action == U"down") && ((end < entry_list.size()) && (entry_list[end].depth == entry_list[index].depth)))
        {
            size_t next_end = get_subtree_end(end);
            rotate(entry_list.begin() + static_cast<ptrdiff_t>(index), entry_list.begin() + static_cast<ptrdiff_t>(end), entry_list.begin() + static_cast<ptrdiff_t>(next_end));
            selected += static_cast<int64_t>(next_end - end);
        }
        else if((action == U"left") && (entry_list[index].depth > 0u))
        {
            size_t parent_index = index;

            while(entry_list[parent_index].depth >= entry_list[index].depth)
            {
                parent_index--;
            }

            size_t parent_end = get_subtree_end(parent_index);

            for(size_t child = index;child < end;child++)
            {
                entry_list[child].depth--;
            }

            rotate(entry_list.begin() + static_cast<ptrdiff_t>(index), entry_list.begin() + static_cast<ptrdiff_t>(end), entry_list.begin() + static_cast<ptrdiff_t>(parent_end));
            selected += static_cast<int64_t>(parent_end - end);
        }
        else if(action == U"right")
        {
            size_t previous = get_previous_sibling(index);

            if((previous < index) && !get_entry_flag(entry_list[previous], get_field_name(designer_property_role_t::separator), false))
            {
                for(size_t child = index;child < end;child++)
                {
                    entry_list[child].depth++;
                }
            }
        }
    }

    normalize_depth();
    refresh_list(selected);
    request_editor_refresh();
}

void designer_menu_dialog::bind_action(const u32string &name, const u32string &text)
{
    auto button_action = dynamic_pointer_cast<button>(get_control_list()[U"button_" + name].shared_from_this());
    button_action->set_text(text);

    button_action->on_click += [this, name](control_base &, event_args_t &)
    {
        execute_action(name);
    };
}

designer_menu_dialog::designer_menu_dialog(const u32string &name) : designer_menu_dialog_ui(name)
{
    set_title(language.get_text(U"edit_menu"));

    listbox_menu->on_selection_changed += [this](control_base &, event_args_t &)
    {
        if(!refreshing)
        {
            request_editor_refresh();
        }
    };

    bind_textbox(get_field_name(designer_property_role_t::identity));
    bind_textbox(get_field_name(designer_property_role_t::text));
    create_shortcut_editor();
    dynamic_cast<label &>(get_control_list()[U"label_icon"]).set_text(language.get_text(U"property_icon"));
    button_choose_icon->set_text(language.get_text(U"image_replace"));

    button_choose_icon->on_click += [this](control_base &, event_args_t &)
    {
        choose_icon();
    };

    for(const auto &definition : design_schema::get_property_definition_list(get_entry_type()))
    {
        if(definition.menu_editor && (definition.type == designer_value_type_t::boolean))
        {
            bind_option(definition.name);
        }
    }

    for(const auto &[action, glyph] : vector<pair<u32string, u32string>>{{U"left", U"←"}, {U"right", U"→"}, {U"up", U"↑"}, {U"down", U"↓"}})
    {
        bind_action(action, glyph);
    }

    for(const u32string &action : {U"add", U"insert", U"remove", U"confirm", U"cancel"})
    {
        bind_action(action, language.get_text(action));
    }

    refresh_editor();
    bind_designer_dialog_layout(*this, std::array{button_add.get(), button_insert.get(), button_remove.get(), button_confirm.get(), button_cancel.get()});
}

designer_menu_dialog::~designer_menu_dialog()
{
    on_size_changed.clear();
    lifetime.reset();
    listbox_menu->on_selection_changed.clear();
    textbox_name->on_text_changed.clear();
    textbox_text->on_text_changed.clear();
    combobox_shortcut->on_selection_changed.clear();
    button_choose_icon->on_click.clear();

    for(const auto &modifier : {checkbox_shortcut_ctrl, checkbox_shortcut_alt, checkbox_shortcut_shift, checkbox_shortcut_win})
    {
        modifier->on_checked_changed.clear();
    }

    for(const auto &option : {combobox_checkable, combobox_checked, combobox_enabled, combobox_visible})
    {
        option->on_selection_changed.clear();
    }

    for(const auto &action : {button_left, button_right, button_up, button_down, button_add, button_insert, button_remove, button_confirm, button_cancel})
    {
        action->on_click.clear();
    }
}

void designer_menu_dialog::set_source(const design_node_t &window_node, function<bool(designer_menu_dialog &, u32string &)> callback)
{
    entry_list.clear();
    original_list.clear();
    original_bar = {};
    has_bar = false;

    for(const auto &child : window_node.child_list)
    {
        if(child.type == design_schema::get_type_name(designer_node_type_t::menu))
        {
            if(has_bar)
            {
                throw designer_error(U"designer_collection", "window_has_one_menubar");
            }

            has_bar = true;
            original_bar = child;
            append_source(child, 0u);
        }
    }

    original_list = entry_list;
    writer = move(callback);
    normalize_depth();
    refresh_list(entry_list.empty() ? -1 : 0);
    refresh_editor();
}

vector<design_node_t> designer_menu_dialog::get_menuitem_list() const
{
    validate_entry_list();
    vector<design_node_t> result;
    vector<design_node_t *> parent_stack;

    for(const auto &entry : entry_list)
    {
        parent_stack.resize(entry.depth);
        auto &target_list = parent_stack.empty() ? result : parent_stack.back()->child_list;
        target_list.push_back(entry.node);
        parent_stack.push_back(&target_list.back());
    }

    return result;
}

void designer_menu_dialog::apply_to_document(design_document &document, uint64_t window_key) const
{
    validate_entry_list();
    const auto &window_node = document.get_node(window_key);
    vector<design_node_t> bar_list;

    for(const auto &child : window_node.child_list)
    {
        if(child.type == design_schema::get_type_name(designer_node_type_t::menu))
        {
            bar_list.push_back(child);
        }
    }

    if((has_bar && ((bar_list.size() != 1u) || (design_serialization::encode_node(bar_list.front()) != design_serialization::encode_node(original_bar)))) || (!has_bar && !bar_list.empty()))
    {
        throw designer_error(U"designer_collection", "menu_source_is_unchanged");
    }

    document.begin_transaction();

    try
    {
        uint64_t bar_key = has_bar ? original_bar.key : document.add_control(window_key, design_schema::get_type_name(designer_node_type_t::menu), U"menu_main", design_schema::get_control_registration(document.get_node(window_key).type).collection_name);
        set<u32string> reserved_name_set;
        set<uint64_t> retained_key_set;

        for(const auto &entry : entry_list)
        {
            reserved_name_set.insert(entry.node.name);

            if(entry.node.key != 0u)
            {
                retained_key_set.insert(entry.node.key);
            }
        }

        for(const auto &entry : original_list)
        {
            reserved_name_set.insert(entry.node.name);
        }

        size_t temporary_index = 0u;

        auto create_temporary_name = [&]()
        {
            u32string name;

            do
            {
                temporary_index++;
                name = U"menu_edit_temporary_" + form_designer_support::convert_str_to_u32str(to_string(temporary_index));
            }
            while(!reserved_name_set.insert(name).second);
            return name;
        };

        for(const auto &entry : original_list)
        {
            document.rename_node(entry.node.key, create_temporary_name());
        }

        for(const auto &entry : original_list)
        {
            document.move_node(entry.node.key, bar_key, U"control_list", document.get_node(bar_key).child_list.size());
        }

        for(const auto &entry : original_list)
        {
            if(!retained_key_set.contains(entry.node.key))
            {
                document.remove_node(entry.node.key);
            }
        }

        vector<uint64_t> parent_stack;
        map<uint64_t, size_t> child_index_map;
        vector<pair<uint64_t, u32string>> name_list;

        for(const auto &entry : entry_list)
        {
            parent_stack.resize(entry.depth);
            uint64_t parent_key = parent_stack.empty() ? bar_key : parent_stack.back();
            uint64_t key = entry.node.key;

            if(key == 0u)
            {
                key = document.add_control(bar_key, get_entry_type(), create_temporary_name(), U"control_list");
            }

            document.move_node(key, parent_key, U"control_list", child_index_map[parent_key]++);

            for(const auto &[name, value] : entry.node.property_map.get_item_list())
            {
                document.set_property(key, name, value);
            }

            parent_stack.push_back(key);
            name_list.emplace_back(key, entry.node.name);
        }

        for(const auto &[key, name] : name_list)
        {
            document.rename_node(key, name);
        }

        document.commit_transaction();
    }
    catch(...)
    {
        document.rollback_transaction();
        throw;
    }
}

void designer_menu_dialog::combobox_value_changed(combobox &option)
{
    int64_t selected = listbox_menu->get_selected_index();

    if((refreshing || (selected < 0)) || (static_cast<size_t>(selected) >= entry_list.size()))
    {
        return;
    }

    auto &entry = entry_list[static_cast<size_t>(selected)];
    u32string name = option.get_name().substr(u32string(U"combobox_").size());
    bool value = option.get_selected_index() == 1;
    set_entry_value(entry, name, value);

    if((name == U"checkable") && !value)
    {
        set_entry_value(entry, U"checked", false);
    }

    refresh_list(selected);
}