#include "designer_menu_dialog.h"
#include "designer_error.h"
#include "designer_image_dialog.h"
#include "drawing_image.h"
#include "document/design_serialization.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/checkbox.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/label.h"
#include "easyvr/control/image.h"
#include "easyvr/control/listbox.h"
#include "easyvr/control/textbox.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/internal/control_access.h"
#include "easyvr/dialog/messagebox.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvr;

bool designer_menu_dialog::get_entry_flag(const menu_entry_t &entry, const u32string &name, bool fallback)
{
    return entry.node.property_map.contains(name) ? entry.node.property_map.get_property<bool>(name) : fallback;
}

u32string designer_menu_dialog::get_entry_text(const menu_entry_t &entry)
{
    if(get_entry_flag(entry, U"separator", false))
    {
        return U"-";
    }

    const auto &property_map = entry.node.property_map;
    return property_map.contains(U"text") ? property_map.get_property<u32string>(U"text") : entry.node.name;
}

void designer_menu_dialog::set_entry_value(menu_entry_t &entry, const u32string &name, property_value value)
{
    entry.node.property_map.remove(name);
    entry.node.property_map.insert(name, move(value));
}

void designer_menu_dialog::append_source(const design_node_t &node, size_t depth)
{
    for(const auto &child : node.child_list)
    {
        if(child.type != U"menuitem")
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

void designer_menu_dialog::normalize_depth()
{
    size_t maximum_depth = 0u;

    for(auto &entry : entry_list)
    {
        entry.depth = min(entry.depth, maximum_depth);
        maximum_depth = get_entry_flag(entry, U"separator", false) ? entry.depth : (entry.depth + size_t{1u});
    }
}

void designer_menu_dialog::refresh_action_state()
{
    int64_t selection = listbox_menu->get_selected_index();
    bool selected = (selection >= 0) && (static_cast<size_t>(selection) < entry_list.size());

    for(auto &action : action_list)
    {
        const auto &name = action->get_name();
        bool action_enabled = true;

        if((name == U"button_remove") || (name == U"button_left"))
        {
            action_enabled = selected && ((name != U"button_left") || (entry_list[static_cast<size_t>(selection)].depth > 0u));
        }
        else if(name == U"button_up")
        {
            action_enabled = selected && (selection > 0);
        }
        else if(name == U"button_down")
        {
            action_enabled = selected && ((static_cast<size_t>(selection) + size_t{1u}) < entry_list.size());
        }
        else if(name == U"button_right")
        {
            action_enabled = selected && (selection > 0);

            if(action_enabled)
            {
                size_t index = static_cast<size_t>(selection);
                action_enabled = (entry_list[index].depth <= entry_list[index - size_t{1u}].depth) && !get_entry_flag(entry_list[index - size_t{1u}], U"separator", false);
            }
        }

        action->set_enabled(action_enabled);
    }
}

void designer_menu_dialog::refresh_shortcut(const u32string &value)
{
    for(const auto &modifier : shortcut_modifier_list)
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
            shortcut_modifier_list[0u]->set_checked(true);
        }
        else if(((key == keyboard_key_t::alt) || (key == keyboard_key_t::left_alt)) || (key == keyboard_key_t::right_alt))
        {
            shortcut_modifier_list[1u]->set_checked(true);
        }
        else if(((key == keyboard_key_t::shift) || (key == keyboard_key_t::left_shift)) || (key == keyboard_key_t::right_shift))
        {
            shortcut_modifier_list[2u]->set_checked(true);
        }
        else if(((key == keyboard_key_t::meta) || (key == keyboard_key_t::left_meta)) || (key == keyboard_key_t::right_meta))
        {
            shortcut_modifier_list[3u]->set_checked(true);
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

    combobox_shortcut->set_item_list(key_list);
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
        for(const auto &modifier : shortcut_modifier_list)
        {
            if(modifier->get_checked())
            {
                value += modifier->get_text() + U"+";
            }
        }

        value += combobox_shortcut->get_item_list().at(static_cast<size_t>(selected));
    }
    else if(clear_modifier)
    {
        refreshing = true;

        for(const auto &modifier : shortcut_modifier_list)
        {
            modifier->set_checked(false);
        }

        refreshing = false;
    }

    auto &property_map = target->node.property_map;

    if(property_map.contains(U"shortcut") ? (property_map.get_property<u32string>(U"shortcut") == value) : value.empty())
    {
        return;
    }

    textbox_value_changed(U"shortcut", value);
}

void designer_menu_dialog::create_shortcut_editor()
{
    uint64_t top = FIELD_TOP + (uint64_t{2u} * FIELD_PITCH);
    auto label_shortcut = make_shared<label>(U"label_shortcut");
    label_shortcut->set_text(language.get_text(U"property_shortcut"));
    label_shortcut->set_rect(rectangle_t{LIST_WIDTH + (MARGIN * uint64_t{2u}), top, FIELD_LEFT - (LIST_WIDTH + (MARGIN * uint64_t{2u})), FIELD_HEIGHT});
    get_control_list().add(label_shortcut);
    const vector<pair<u32string, u32string>> MODIFIER_LIST{{U"ctrl", U"Ctrl"}, {U"alt", U"Alt"}, {U"shift", U"Shift"}, {U"win", U"Win"}};
    uint64_t left = FIELD_LEFT;
    const uint64_t MODIFIER_WIDTH = FIELD_WIDTH / static_cast<uint64_t>(MODIFIER_LIST.size());

    for(const auto &[name, text] : MODIFIER_LIST)
    {
        auto modifier = make_shared<checkbox>(U"checkbox_shortcut_" + name);
        modifier->set_text(text);
        modifier->set_rect(rectangle_t{left, top, MODIFIER_WIDTH, FIELD_HEIGHT});

        modifier->on_checked_changed += [this](control_base &, event_data_t &)
        {
            shortcut_value_changed(false);
        };

        get_control_list().add(modifier);
        shortcut_modifier_list.push_back(modifier);
        left += MODIFIER_WIDTH;
    }

    top += FIELD_PITCH;
    auto label_key = make_shared<label>(U"label_shortcut_key");
    label_key->set_text(language.get_text(U"shortcut_key"));
    label_key->set_rect(rectangle_t{LIST_WIDTH + (MARGIN * uint64_t{2u}), top, FIELD_LEFT - (LIST_WIDTH + (MARGIN * uint64_t{2u})), FIELD_HEIGHT});
    get_control_list().add(label_key);
    shortcut_key_list.push_back(language.get_text(U"shortcut_none"));

    for(char32_t character = U'A';character <= U'Z';character++)
    {
        shortcut_key_list.push_back(u32string(1u, character));
    }

    for(char32_t character = U'0';character <= U'9';character++)
    {
        shortcut_key_list.push_back(u32string(1u, character));
    }

    static constexpr uint32_t FUNCTION_KEY_COUNT = 24u;

    for(uint32_t index = 1u;index <= FUNCTION_KEY_COUNT;index++)
    {
        shortcut_key_list.push_back(U"F" + convert_str_to_u32str(to_string(index)));
    }

    for(const u32string &key : {U"Backspace", U"Tab", U"Enter", U"Escape", U"Space", U"Left", U"Right", U"Up", U"Down", U"Home", U"End", U"PageUp", U"PageDown", U"Insert", U"Delete", U"Pause", U"CapsLock", U"NumLock", U"ScrollLock", U"Menu", U"`", U"-", U"=", U"[", U"]", U"\\", U";", U"'", U",", U".", U"/"})
    {
        shortcut_key_list.push_back(key);
    }

    combobox_shortcut = make_shared<combobox>(U"combobox_shortcut");
    combobox_shortcut->set_editable(false);
    combobox_shortcut->set_rect(rectangle_t{FIELD_LEFT, top, FIELD_WIDTH, FIELD_HEIGHT});

    combobox_shortcut->on_selection_changed += [this](control_base &, event_data_t &)
    {
        shortcut_value_changed(true);
    };

    get_control_list().add(combobox_shortcut);
}

void designer_menu_dialog::refresh_icon()
{
    auto entry = ranges::find_if(entry_list, [this](const menu_entry_t &value)
    {
        return value.edit_id == editor_edit_id;
    });

    bool valid = entry != entry_list.end();
    bool icon_enabled = valid && !get_entry_flag(*entry, U"separator", false);
    button_choose_icon->set_enabled(icon_enabled);
    image_icon->set_enabled(icon_enabled);
    u32string data = (valid && entry->node.property_map.contains(U"icon")) ? entry->node.property_map.get_property<u32string>(U"icon") : u32string{};
    image_icon->set_source(data.empty() ? shared_ptr<const drawing_image>{} : drawing_image::load_ico(decode_base64(convert_u32str_to_str(data))));
}

void designer_menu_dialog::choose_icon()
{
    auto entry = ranges::find_if(entry_list, [this](const menu_entry_t &value)
    {
        return value.edit_id == editor_edit_id;
    });

    if((icon_picker || (entry == entry_list.end())) || get_entry_flag(*entry, U"separator", false))
    {
        return;
    }

    auto picker = make_shared<designer_image_dialog>(U"menu_icon");
    picker->set_mode(designer_image_dialog_mode_t::icon);
    picker->set_encoded_data(entry->node.property_map.contains(U"icon") ? entry->node.property_map.get_property<u32string>(U"icon") : u32string{});
    size_t edit_id = entry->edit_id;
    weak_ptr<control_base> weak_owner = weak_from_this();
    weak_ptr<designer_image_dialog> weak_picker = picker;

    picker->on_closed += [weak_owner, weak_picker, edit_id](control_base &, event_data_t &)
    {
        auto owner = dynamic_pointer_cast<designer_menu_dialog>(weak_owner.lock());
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

        auto target = ranges::find_if(owner->entry_list, [edit_id](const menu_entry_t &value)
        {
            return value.edit_id == edit_id;
        });

        if(target == owner->entry_list.end())
        {
            return;
        }

        set_entry_value(*target, U"icon", selected->get_encoded_data());
        owner->refresh_icon();
    };

    icon_picker = picker;
    picker->show_dialog(*this);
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
        refresh_shortcut(entry.node.property_map.contains(U"shortcut") ? entry.node.property_map.get_property<u32string>(U"shortcut") : u32string{});
    }
    else
    {
        textbox_name->set_text(U"");
        textbox_text->set_text(U"");
        refresh_shortcut(U"");
    }

    combobox_shortcut->set_enabled(valid);

    for(const auto &modifier : shortcut_modifier_list)
    {
        modifier->set_enabled(valid);
    }

    for(const auto &option : option_list)
    {
        const u32string name = option->get_name().substr(u32string(U"combobox_").size());
        bool fallback = (name == U"enabled") || (name == U"visible");
        option->set_enabled(valid);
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

        if(entry.node.property_map.contains(U"shortcut"))
        {
            const auto &shortcut = entry.node.property_map.get_property<u32string>(U"shortcut");

            if(!shortcut.empty())
            {
                text += U"    " + shortcut;
            }
        }

        text_list.push_back(move(text));
    }

    listbox_menu->set_item_list(text_list);
    listbox_menu->set_selected_index(selection);

    if(selection >= 0)
    {
        const uint64_t INDEX = static_cast<uint64_t>(selection);
        const uint64_t VISIBLE_COUNT = LIST_HEIGHT / listbox_menu->get_row_height();

        if(INDEX < control_access::get_scroll_offset(*listbox_menu))
        {
            control_access::set_scroll_offset(*listbox_menu, INDEX);
        }
        else if(INDEX >= (control_access::get_scroll_offset(*listbox_menu) + VISIBLE_COUNT))
        {
            control_access::set_scroll_offset(*listbox_menu, (INDEX - VISIBLE_COUNT) + uint64_t{1u});
        }
    }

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

    if(name == U"name")
    {
        entry.node.name = value;
    }
    else
    {
        set_entry_value(entry, name, value);

        if(name == U"text")
        {
            set_entry_value(entry, U"separator", value == U"-");
            normalize_depth();
            refreshing = true;
            option_list.back()->set_selected_index((value == U"-") ? 1 : 0);
            refreshing = false;
            refresh_icon();
        }
    }

    refresh_list(selected);
}

shared_ptr<textbox> designer_menu_dialog::create_textbox(const u32string &name, uint64_t row)
{
    uint64_t top = FIELD_TOP + (row * FIELD_PITCH);
    auto label_name = make_shared<label>(U"label_" + name);
    label_name->set_text(name);
    label_name->set_rect(rectangle_t{LIST_WIDTH + (MARGIN * uint64_t{2u}), top, FIELD_LEFT - (LIST_WIDTH + (MARGIN * uint64_t{2u})), FIELD_HEIGHT});
    get_control_list().add(label_name);
    auto textbox_value = make_shared<textbox>(U"textbox_" + name);
    textbox_value->set_rect(rectangle_t{FIELD_LEFT, top, FIELD_WIDTH, FIELD_HEIGHT});

    textbox_value->on_text_changed += [this, name, field = textbox_value.get()](control_base &, event_data_t &)
    {
        textbox_value_changed(name, field->get_text());
    };

    get_control_list().add(textbox_value);
    return textbox_value;
}

void designer_menu_dialog::create_option(const u32string &name, uint64_t row)
{
    uint64_t top = FIELD_TOP + (row * FIELD_PITCH);
    auto label_name = make_shared<label>(U"label_" + name);
    label_name->set_text(name);
    label_name->set_rect(rectangle_t{LIST_WIDTH + (MARGIN * uint64_t{2u}), top, FIELD_LEFT - (LIST_WIDTH + (MARGIN * uint64_t{2u})), FIELD_HEIGHT});
    get_control_list().add(label_name);
    auto combobox_value = make_shared<combobox>(U"combobox_" + name);
    combobox_value->set_rect(rectangle_t{FIELD_LEFT, top, FIELD_WIDTH, FIELD_HEIGHT});
    combobox_value->set_item_list({U"false", U"true"});
    size_t index = option_list.size();

    combobox_value->on_selection_changed += [this, index](control_base &, event_data_t &)
    {
        combobox_value_changed(index);
    };

    get_control_list().add(combobox_value);
    option_list.push_back(combobox_value);
}

void designer_menu_dialog::validate_entry_list() const
{
    vector<size_t> parent_stack;
    set<pair<size_t, u32string>> name_set;

    for(size_t index = 0u;index < entry_list.size();index++)
    {
        const auto &entry = entry_list[index];
        validate_name(entry.node.name);

        if(entry.node.property_map.contains(U"icon"))
        {
            const auto &encoded_icon = entry.node.property_map.get_property<u32string>(U"icon");

            if(!encoded_icon.empty())
            {
                static_cast<void>(drawing_image::load_ico(decode_base64(convert_u32str_to_str(encoded_icon))));
            }
        }

        if(entry.depth > parent_stack.size())
        {
            throw designer_error(U"designer_tree", "entry.depth <= parent_stack.size()");
        }

        parent_stack.resize(entry.depth);
        size_t parent_index = parent_stack.empty() ? entry_list.size() : parent_stack.back();

        if(!name_set.emplace(parent_index, entry.node.name).second)
        {
            throw designer_error(U"designer_duplicate_name", "name_is_unique_in_parent_menu");
        }

        if(!parent_stack.empty() && get_entry_flag(entry_list[parent_index], U"separator", false))
        {
            throw designer_error(U"designer_tree", "parent_is_not_separator");
        }

        parent_stack.push_back(index);
    }
}

void designer_menu_dialog::request_editor_refresh()
{
    if(editor_refresh_pending)
    {
        return;
    }

    auto &runtime = ui_runtime::get_current();
    bool has_editor_focus = false;

    for(const auto &field : {textbox_name, textbox_text})
    {
        has_editor_focus = has_editor_focus || (runtime.focus == field->get_id());
    }

    if(!has_editor_focus)
    {
        refresh_editor();
        return;
    }

    editor_refresh_pending = true;
    weak_ptr<uint8_t> weak_lifetime = lifetime;

    runtime.hide_input_ui([this, weak_lifetime](const json &)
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
        validate_entry_list();
        u32string error;

        if(writer && !writer(*this, error))
        {
            messagebox::show(*this, error, language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error);
            return;
        }

        close("ok");
    }
    catch(const exception &failure)
    {
        messagebox::show(*this, convert_str_to_u32str(get_error_message(failure)), language.get_text(U"error"), messagebox_button_set_t::ok, messagebox_icon_t::error);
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

        ui_runtime::get_current().hide_input_ui([this, weak_lifetime](const json &response)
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

    int64_t selected = listbox_menu->get_selected_index();

    if((action == U"add") || (action == U"insert"))
    {
        size_t index = ((action == U"insert") && (selected >= 0)) ? static_cast<size_t>(selected) : entry_list.size();
        menu_entry_t entry;
        entry.edit_id = next_edit_id++;
        size_t suffix = entry_list.size();
        set<u32string> name_set;

        for(const auto &item : entry_list)
        {
            name_set.insert(item.node.name);
        }

        do
        {
            suffix++;
            entry.node.name = U"menuitem_" + convert_str_to_u32str(to_string(suffix));
        }
        while(name_set.contains(entry.node.name));
        entry.node.type = U"menuitem";
        entry.node.collection_name = U"menuitem_list";
        entry.depth = (selected >= 0) ? entry_list[static_cast<size_t>(selected)].depth : 0u;
        set_entry_value(entry, U"text", entry.node.name);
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
        else if((action == U"left") && (entry_list[index].depth > 0u))
        {
            for(size_t child = index;child < end;child++)
            {
                entry_list[child].depth--;
            }
        }
        else if(((action == U"right") && (index > 0u)) && ((entry_list[index].depth <= entry_list[index - size_t{1u}].depth) && !get_entry_flag(entry_list[index - size_t{1u}], U"separator", false)))
        {
            for(size_t child = index;child < end;child++)
            {
                entry_list[child].depth++;
            }
        }
    }

    normalize_depth();
    refresh_list(selected);
    request_editor_refresh();
}

void designer_menu_dialog::create_action(const u32string &name, const u32string &text, const rectangle_t &rectangle)
{
    auto button_action = make_shared<button>(U"button_" + name);
    button_action->set_text(text);
    button_action->set_rect(rectangle);

    button_action->on_click += [this, name](control_base &, event_data_t &)
    {
        execute_action(name);
    };

    get_control_list().add(button_action);
    action_list.push_back(button_action);
}

designer_menu_dialog::designer_menu_dialog(const u32string &name) : window(name)
{
    set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
    set_title(language.get_text(U"edit_menu"));
    listbox_menu = make_shared<listbox>(U"listbox_menu");
    listbox_menu->set_rect(rectangle_t{MARGIN, LIST_TOP, LIST_WIDTH, LIST_HEIGHT});
    listbox_menu->set_clear_selection_on_blank_click(true);

    listbox_menu->on_selection_changed += [this](control_base &, event_data_t &)
    {
        if(!refreshing)
        {
            request_editor_refresh();
        }
    };

    get_control_list().add(listbox_menu);
    textbox_name = create_textbox(U"name", 0u);
    textbox_text = create_textbox(U"text", 1u);
    create_shortcut_editor();
    auto label_icon = make_shared<label>(U"label_icon");
    label_icon->set_text(language.get_text(U"property_icon"));
    label_icon->set_rect(rectangle_t{ICON_LEFT, FIELD_TOP, ICON_SIZE, FIELD_HEIGHT});
    get_control_list().add(label_icon);
    image_icon = make_shared<image>(U"image_icon");
    image_icon->set_rect(rectangle_t{ICON_LEFT, ICON_TOP, ICON_SIZE, ICON_SIZE});
    image_icon->set_stretch_mode(U"contain");
    get_control_list().add(image_icon);
    button_choose_icon = make_shared<button>(U"button_choose_icon");
    button_choose_icon->set_text(language.get_text(U"image_replace"));
    button_choose_icon->set_rect(rectangle_t{ICON_LEFT, (ICON_TOP + ICON_SIZE) + ACTION_GAP, ICON_SIZE, ACTION_HEIGHT});

    button_choose_icon->on_click += [this](control_base &, event_data_t &)
    {
        choose_icon();
    };

    get_control_list().add(button_choose_icon);
    uint64_t row = 4u;

    for(const u32string &option : {U"enabled", U"visible", U"checkable", U"checked", U"separator"})
    {
        create_option(option, row);
        row++;
    }

    uint64_t left = MARGIN;

    for(const auto &[action, glyph] : vector<pair<u32string, u32string>>{{U"left", U"←"}, {U"right", U"→"}, {U"up", U"↑"}, {U"down", U"↓"}})
    {
        create_action(action, glyph, rectangle_t{left, FIELD_TOP, NAVIGATION_WIDTH, ACTION_HEIGHT});
        left += NAVIGATION_WIDTH + ACTION_GAP;
    }

    left = MARGIN;

    for(const u32string &action : {U"add", U"insert", U"remove"})
    {
        create_action(action, language.get_text(action), rectangle_t{left, ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
        left += ACTION_WIDTH + ACTION_GAP;
    }

    create_action(U"confirm", language.get_text(U"confirm"), rectangle_t{WINDOW_WIDTH - (MARGIN + ((ACTION_WIDTH * uint64_t{2u}) + ACTION_GAP)), ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
    create_action(U"cancel", language.get_text(U"cancel"), rectangle_t{WINDOW_WIDTH - (MARGIN + ACTION_WIDTH), ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
    refresh_editor();
}

designer_menu_dialog::~designer_menu_dialog()
{
    lifetime.reset();

    if(icon_picker && !icon_picker->get_closed())
    {
        icon_picker->close();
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
        if(child.type == U"menubar")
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
        if(child.type == U"menubar")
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
        uint64_t bar_key = has_bar ? original_bar.key : document.add_control(window_key, U"menubar", U"menu_main", U"menu");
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
                name = U"menu_edit_temporary_" + convert_str_to_u32str(to_string(temporary_index));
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
            document.move_node(entry.node.key, bar_key, U"menuitem_list", document.get_node(bar_key).child_list.size());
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
                key = document.add_control(bar_key, U"menuitem", create_temporary_name(), U"menuitem_list");
            }

            document.move_node(key, parent_key, U"menuitem_list", child_index_map[parent_key]++);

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

void designer_menu_dialog::combobox_value_changed(size_t index)
{
    int64_t selected = listbox_menu->get_selected_index();

    if((refreshing || (selected < 0)) || (static_cast<size_t>(selected) >= entry_list.size()))
    {
        return;
    }

    auto &entry = entry_list[static_cast<size_t>(selected)];
    const auto &option = option_list.at(index);
    u32string name = option->get_name().substr(u32string(U"combobox_").size());
    bool value = option->get_selected_index() == 1;
    set_entry_value(entry, name, value);

    if(name == U"separator")
    {
        if(value)
        {
            set_entry_value(entry, U"text", u32string(U"-"));
        }
        else if(get_entry_text(entry) == U"-")
        {
            set_entry_value(entry, U"text", entry.node.name);
        }

        normalize_depth();
        refreshing = true;
        textbox_text->set_text(get_entry_text(entry));
        refresh_icon();
        refreshing = false;
    }

    refresh_list(selected);
}