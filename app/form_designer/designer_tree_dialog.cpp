#include "designer_tree_dialog.h"
#include "designer_dialog_layout.h"
#include "application_support.h"
#include "designer_error.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

bool designer_tree_dialog::get_is_entry_list_valid() const
{
    size_t maximum_depth = 0u;

    for(const auto &entry : entry_list)
    {
        if(entry.depth > maximum_depth)
        {
            return false;
        }

        maximum_depth = entry.depth + size_t{1u};
    }

    return true;
}

void designer_tree_dialog::validate_entry_list() const
{
    if(!get_is_entry_list_valid())
    {
        throw designer_error(U"designer_tree", "node depth follows its preceding parent");
    }
}

size_t designer_tree_dialog::get_subtree_end(size_t index) const
{
    size_t end = index + size_t{1u};

    while((end < entry_list.size()) && (entry_list[end].depth > entry_list[index].depth))
    {
        end++;
    }

    return end;
}

optional<size_t> designer_tree_dialog::get_previous_sibling(size_t index) const
{
    size_t candidate = index;

    while(candidate > 0u)
    {
        candidate--;

        if(entry_list[candidate].depth < entry_list[index].depth)
        {
            return {};
        }

        if(entry_list[candidate].depth == entry_list[index].depth)
        {
            return candidate;
        }
    }

    return {};
}

optional<size_t> designer_tree_dialog::get_next_sibling(size_t index) const
{
    size_t end = get_subtree_end(index);

    if((end < entry_list.size()) && (entry_list[end].depth == entry_list[index].depth))
    {
        return end;
    }

    return {};
}

optional<size_t> designer_tree_dialog::get_parent_index(size_t index) const
{
    if(entry_list[index].depth == 0u)
    {
        return {};
    }

    size_t candidate = index;

    while(candidate > 0u)
    {
        candidate--;

        if(entry_list[candidate].depth < entry_list[index].depth)
        {
            return candidate;
        }
    }

    return {};
}

void designer_tree_dialog::refresh_action_state()
{
    int64_t selected = listbox_node->get_selected_index();
    bool valid = (selected >= 0) && (static_cast<size_t>(selected) < entry_list.size());

    for(const auto &action : {button_left, button_right, button_up, button_down, button_add, button_insert, button_remove, button_confirm, button_cancel})
    {
        const auto &name = action->get_name();
        bool action_enabled = true;

        if(name == U"button_remove")
        {
            action_enabled = valid;
        }
        else if(name == U"button_left")
        {
            action_enabled = valid && get_parent_index(static_cast<size_t>(selected)).has_value();
        }
        else if((name == U"button_up") || (name == U"button_right"))
        {
            action_enabled = valid && get_previous_sibling(static_cast<size_t>(selected)).has_value();
        }
        else if(name == U"button_down")
        {
            action_enabled = valid && get_next_sibling(static_cast<size_t>(selected)).has_value();
        }

        action->set_enabled(action_enabled);
    }
}

void designer_tree_dialog::refresh_editor()
{
    refreshing = true;
    int64_t selected = listbox_node->get_selected_index();
    bool valid = (selected >= 0) && (static_cast<size_t>(selected) < entry_list.size());
    editor_edit_id = valid ? entry_list[static_cast<size_t>(selected)].edit_id : 0u;
    textbox_name->set_enabled(valid);
    textbox_text->set_enabled(valid);
    checkbox_expanded->set_enabled(valid);
    textbox_name->set_text(valid ? entry_list[static_cast<size_t>(selected)].node.tag : u32string{});
    textbox_text->set_text(valid ? entry_list[static_cast<size_t>(selected)].node.text : u32string{});
    checkbox_expanded->set_checked(valid && entry_list[static_cast<size_t>(selected)].node.expanded);
    refreshing = false;
    refresh_action_state();
}

void designer_tree_dialog::request_editor_refresh()
{
    if(editor_refresh_pending)
    {
        return;
    }

    if(!textbox_name->get_focused() && !textbox_text->get_focused())
    {
        refresh_editor();
        return;
    }

    editor_refresh_pending = true;
    size_t revision = source_revision;
    weak_ptr<uint8_t> weak_lifetime = lifetime;

    hide_input_ui([this, weak_lifetime, revision](bool)
    {
        if((weak_lifetime.expired() || get_closed()) || (source_revision != revision))
        {
            return;
        }

        editor_refresh_pending = false;
        refresh_editor();
    });
}

void designer_tree_dialog::refresh_list(int64_t selection)
{
    refreshing = true;
    vector<u32string> text_list;
    text_list.reserve(entry_list.size());

    for(const auto &entry : entry_list)
    {
        u32string value(entry.depth * INDENT_WIDTH, U'.');
        value += entry.node.text.empty() ? entry.node.tag : entry.node.text;
        text_list.push_back(move(value));
    }

    listbox_node->get_item_list().assign(text_list);
    listbox_node->set_selected_index(selection);
    refreshing = false;
    refresh_action_state();
}

void designer_tree_dialog::textbox_value_changed()
{
    if(refreshing)
    {
        return;
    }

    auto entry = ranges::find_if(entry_list, [this](const node_entry_t &value)
    {
        return value.edit_id == editor_edit_id;
    });

    if(entry == entry_list.end())
    {
        return;
    }

    entry->node.tag = textbox_name->get_text();
    entry->node.text = textbox_text->get_text();
    entry->node.expanded = checkbox_expanded->get_checked();
    refresh_list(listbox_node->get_selected_index());
}

shared_ptr<textbox> designer_tree_dialog::bind_textbox(const u32string &name)
{
    auto field = dynamic_pointer_cast<textbox>(get_control_list()[U"textbox_" + name].shared_from_this());

    field->on_text_changed += [this](control_base &, event_args_t &)
    {
        textbox_value_changed();
    };

    return field;
}

void designer_tree_dialog::confirm_edit()
{
    if(!get_is_entry_list_valid())
    {
        confirm_pending = false;
        show_messagebox(language.get_text(U"designer_tree"), language.get_text(U"error"), messagebox_icon_t::error, *this);
        return;
    }

    try
    {
        u32string error;

        if(writer && !writer(*this, error))
        {
            confirm_pending = false;
            show_messagebox(error, language.get_text(U"error"), messagebox_icon_t::error, *this);
            return;
        }

        set_dialog_result(easyvrui::dialog_result_t::ok);
    }
    catch(const exception &failure)
    {
        confirm_pending = false;
        show_messagebox(language.get_error_text(failure), language.get_text(U"error"), messagebox_icon_t::error, *this);
    }
}

void designer_tree_dialog::execute_action(const u32string &action)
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
        size_t revision = source_revision;
        weak_ptr<uint8_t> weak_lifetime = lifetime;

        hide_input_ui([this, weak_lifetime, revision](bool succeeded)
        {
            if((weak_lifetime.expired() || get_closed()) || (source_revision != revision))
            {
                return;
            }

            if(succeeded)
            {
                confirm_edit();
            }
            else
            {
                confirm_pending = false;
            }
        });

        return;
    }

    int64_t selected = listbox_node->get_selected_index();
    bool valid = (selected >= 0) && (static_cast<size_t>(selected) < entry_list.size());

    if((action == U"add") || (action == U"insert"))
    {
        size_t index = valid ? static_cast<size_t>(selected) : entry_list.size();

        if(valid && (action == U"add"))
        {
            index = get_subtree_end(index);
        }

        node_entry_t entry;
        entry.depth = valid ? entry_list[static_cast<size_t>(selected)].depth : 0u;
        entry.edit_id = next_edit_id++;
        entry.node.text = U"node_" + form_designer_support::convert_str_to_u32str(to_string(entry.edit_id));
        entry_list.insert(entry_list.begin() + static_cast<ptrdiff_t>(index), move(entry));
        selected = static_cast<int64_t>(index);
    }
    else if(valid)
    {
        size_t index = static_cast<size_t>(selected);
        size_t end = get_subtree_end(index);
        size_t selected_id = entry_list[index].edit_id;

        if(action == U"remove")
        {
            for(size_t child = index + size_t{1u};child < end;child++)
            {
                entry_list[child].depth--;
            }

            entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
            selected = min(selected, static_cast<int64_t>(entry_list.size()) - int64_t{1});
        }
        else
        {
            if(action == U"up")
            {
                if(auto previous = get_previous_sibling(index))
                {
                    rotate(entry_list.begin() + static_cast<ptrdiff_t>(*previous), entry_list.begin() + static_cast<ptrdiff_t>(index), entry_list.begin() + static_cast<ptrdiff_t>(end));
                }
            }
            else if(action == U"down")
            {
                if(auto next = get_next_sibling(index))
                {
                    size_t next_end = get_subtree_end(*next);
                    rotate(entry_list.begin() + static_cast<ptrdiff_t>(index), entry_list.begin() + static_cast<ptrdiff_t>(end), entry_list.begin() + static_cast<ptrdiff_t>(next_end));
                }
            }
            else if(action == U"right")
            {
                if(get_previous_sibling(index))
                {
                    for(size_t child = index;child < end;child++)
                    {
                        entry_list[child].depth++;
                    }
                }
            }
            else if(action == U"left")
            {
                if(auto parent_index = get_parent_index(index))
                {
                    size_t parent_end = get_subtree_end(*parent_index);
                    size_t count = end - index;
                    rotate(entry_list.begin() + static_cast<ptrdiff_t>(index), entry_list.begin() + static_cast<ptrdiff_t>(end), entry_list.begin() + static_cast<ptrdiff_t>(parent_end));
                    size_t moved_index = parent_end - count;

                    for(size_t child = moved_index;child < parent_end;child++)
                    {
                        entry_list[child].depth--;
                    }
                }
            }

            auto found = ranges::find(entry_list, selected_id, &node_entry_t::edit_id);
            selected = static_cast<int64_t>(distance(entry_list.begin(), found));
        }
    }

    refresh_list(selected);
    request_editor_refresh();
}

void designer_tree_dialog::bind_action(const u32string &name, const u32string &text)
{
    auto action_button = dynamic_pointer_cast<button>(get_control_list()[U"button_" + name].shared_from_this());
    action_button->set_text(text);

    action_button->on_click += [this, name](control_base &, event_args_t &)
    {
        execute_action(name);
    };
}

designer_tree_dialog::designer_tree_dialog(const u32string &name) : designer_tree_dialog_ui(name)
{
    set_title(language.get_text(U"edit_collection"));

    listbox_node->on_selection_changed += [this](control_base &, event_args_t &)
    {
        if(!refreshing)
        {
            request_editor_refresh();
        }
    };

    bind_textbox(U"name");
    bind_textbox(U"text");

    checkbox_expanded->on_checked_changed += [this](control_base &, event_args_t &)
    {
        textbox_value_changed();
    };

    for(const auto &[action, glyph] : vector<pair<u32string, u32string>>{{U"left", U"←"}, {U"right", U"→"}, {U"up", U"↑"}, {U"down", U"↓"}})
    {
        bind_action(action, glyph);
    }

    for(const u32string &action : {U"add", U"insert", U"remove", U"confirm", U"cancel"})
    {
        bind_action(action, language.get_text(action));
    }

    refresh_list(-1);
    refresh_editor();
    bind_designer_dialog_layout(*this, std::array{button_add.get(), button_insert.get(), button_remove.get(), button_confirm.get(), button_cancel.get()});
}

designer_tree_dialog::~designer_tree_dialog()
{
    on_size_changed.clear();
    lifetime.reset();
    listbox_node->on_selection_changed.clear();
    textbox_name->on_text_changed.clear();
    checkbox_expanded->on_checked_changed.clear();
    textbox_text->on_text_changed.clear();

    for(const auto &action : {button_left, button_right, button_up, button_down, button_add, button_insert, button_remove, button_confirm, button_cancel})
    {
        action->on_click.clear();
    }
}

void designer_tree_dialog::set_source(const vector<design_tree_node_t> &node_list, function<bool(designer_tree_dialog &, u32string &)> callback)
{
    vector<node_entry_t> next_list;
    size_t next_id = next_edit_id;

    function<void(const vector<design_tree_node_t> &, size_t)> append = [&](const vector<design_tree_node_t> &value, size_t depth)
    {
        for(const auto &node : value)
        {
            node_entry_t entry{design_tree_node_t{node.tag, node.text, {}, node.expanded}, depth, next_id++};
            next_list.push_back(move(entry));
            append(node.child_list, depth + size_t{1u});
        }
    };

    append(node_list, 0u);
    entry_list = move(next_list);
    next_edit_id = next_id;
    source_revision++;
    editor_refresh_pending = false;
    confirm_pending = false;
    writer = move(callback);
    refresh_list(entry_list.empty() ? -1 : 0);
    refresh_editor();
}

vector<design_tree_node_t> designer_tree_dialog::get_node_list() const
{
    validate_entry_list();
    vector<design_tree_node_t> result;
    vector<design_tree_node_t *> parent_stack;

    for(const auto &entry : entry_list)
    {
        parent_stack.resize(entry.depth);
        auto &target = parent_stack.empty() ? result : parent_stack.back()->child_list;
        target.push_back(entry.node);
        parent_stack.push_back(&target.back());
    }

    return result;
}