#include "design_surface.h"
#include "application_support.h"
#include "designer_error.h"
#include "designer_render_context.h"
#include <easyvrui.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <limits>
#include <unordered_set>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

uint64_t design_surface::get_menu_key() const
{
    if(((document && preview) && preview->get_menu()) && preview->get_menu()->get_visible())
    {
        for(const auto &child : document->get_root().child_list)
        {
            if(registry->get_registration(child.type).node_type == designer_node_type_t::menu)
            {
                return child.key;
            }
        }
    }

    return 0u;
}

u32string design_surface::get_menu_label(const u32string &text) const
{
    u32string result;

    for(size_t index = 0u;index < text.size();index++)
    {
        if(text[index] == U'&')
        {
            if(((index + 1u) < text.size()) && (text[index + 1u] == U'&'))
            {
                result += U'&';
                index++;
            }
        }
        else
        {
            result += text[index];
        }
    }

    return result;
}

double design_surface::measure_menu_text(const u32string &text, const font_t &font) const
{
    double width = measure_text(text, font);
    return isfinite(width) ? max(0.0, ceil(width)) : 0.0;
}

design_surface::menu_layout_t design_surface::get_menu_layout() const
{
    menu_layout_t result;
    uint64_t key = get_menu_key();

    if(key == 0u)
    {
        return result;
    }

    auto bar = preview->get_menu();
    const auto &menu_node = document->get_node(key);

    for(const auto &node : menu_node.child_list)
    {
        auto item = dynamic_pointer_cast<menuitem>(get_preview_control(node.key));

        if(item && item->get_visible())
        {
            auto rectangle = designer_render_context::get_menu_item_rectangle(*bar, *item);

            if((rectangle.width > 0.0) && (rectangle.height > 0.0))
            {
                result.row_list.push_back(menu_row_t{node.key, 0u, rectangle, true});
            }
        }
    }

    auto body = designer_render_context::get_client_rectangle(*preview);

    for(size_t depth = 0u;depth < menu_path.size();depth++)
    {
        auto anchor = ranges::find(result.row_list, menu_path[depth], &menu_row_t::key);

        if(anchor == result.row_list.end())
        {
            break;
        }

        auto anchor_rectangle = anchor->rectangle;
        bool header = anchor->header;
        const auto &node = document->get_node(anchor->key);
        double width = MENU_MINIMUM_WIDTH;
        double height = 0.0;
        vector<pair<uint64_t, shared_ptr<menuitem>>> item_list;
        optional<pair<uint64_t, shared_ptr<menuitem>>> separator;

        for(const auto &child : node.child_list)
        {
            auto item = dynamic_pointer_cast<menuitem>(get_preview_control(child.key));

            if(!item || !item->get_visible())
            {
                continue;
            }

            if(item->get_separator())
            {
                if(!item_list.empty() && !separator)
                {
                    separator.emplace(child.key, move(item));
                }

                continue;
            }

            if(separator)
            {
                item_list.push_back(move(*separator));
                separator.reset();
                height += MENU_SEPARATOR_HEIGHT;
            }

            width = max(width, (measure_menu_text(get_menu_label(item->get_text()), bar->get_font()) + measure_menu_text(item->get_shortcut(), bar->get_font())) + ((MENU_ICON_EXTENT * 2.0) + (MENU_TEXT_PADDING * 3.0)));
            height += static_cast<double>(bar->get_row_height());
            item_list.emplace_back(child.key, move(item));
        }

        width = min(width, body.width);
        height = min(height, body.height);
        double left = header ? anchor_rectangle.left : (anchor_rectangle.left + anchor_rectangle.width);
        double top = header ? (anchor_rectangle.top + anchor_rectangle.height) : anchor_rectangle.top;

        if(!header && ((left + width) > (body.left + body.width)))
        {
            left = anchor_rectangle.left - width;
        }

        left = clamp(left, body.left, max(body.left, (body.left + body.width) - width));
        top = clamp(top, body.top, max(body.top, (body.top + body.height) - height));
        result.popup_list.push_back(render_rectangle_t{left, top, width, height});
        double bottom = top + height;

        for(const auto &[child_key, item] : item_list)
        {
            double row_height = min(item->get_separator() ? MENU_SEPARATOR_HEIGHT : static_cast<double>(bar->get_row_height()), max(0.0, bottom - top));

            if((row_height <= 0.0) || (item->get_separator() && (row_height >= (bottom - top))))
            {
                break;
            }

            result.row_list.push_back(menu_row_t{child_key, depth + 1u, render_rectangle_t{left, top, width, row_height}, false});
            top += row_height;
        }
    }

    return result;
}

bool design_surface::process_menu_input(control_input_event_args_t &event)
{
    bool down = event.type == control_input_type_t::pointer_down;
    bool up = event.type == control_input_type_t::pointer_up;
    bool move = event.type == control_input_type_t::pointer_move;

    if((!down && !up) && !move)
    {
        if((event.type == control_input_type_t::pointer_leave) && !menu_pressed)
        {
            auto hand = event.hand;

            if(hand == menu_hover_hand)
            {
                menu_hover_key = 0u;
                menu_hover_hand.clear();
                invalidate();
            }
        }

        if(((event.type == control_input_type_t::key_down) && !event.key.empty()) && (parse_keyboard_key(event.key) == keyboard_key_t::escape))
        {
            close_menu();
        }

        return false;
    }

    auto hand = event.hand;

    if(menu_pressed)
    {
        if(up && (hand == menu_hand))
        {
            menu_pressed = false;
            menu_hand.clear();
        }

        return true;
    }

    if(drag_mode != drag_mode_t::none)
    {
        return false;
    }

    auto point = get_pointer_point(event);
    auto layout = get_menu_layout();

    auto found = find_if(layout.row_list.rbegin(), layout.row_list.rend(), [&point](const menu_row_t &row)
    {
        return ((point.x >= row.rectangle.left) && (point.x < (row.rectangle.left + row.rectangle.width))) && ((point.y >= row.rectangle.top) && (point.y < (row.rectangle.top + row.rectangle.height)));
    });

    uint64_t menu_key = get_menu_key();
    bool inside_bar = false;

    if(menu_key != 0u)
    {
        auto rectangle = designer_render_context::get_menu_area_rectangle(*preview);
        inside_bar = ((point.x >= rectangle.left) && (point.x < (rectangle.left + rectangle.width))) && ((point.y >= rectangle.top) && (point.y < (rectangle.top + rectangle.height)));
    }

    if(found == layout.row_list.rend())
    {
        if(down)
        {
            close_menu();

            if(inside_bar)
            {
                menu_pressed = true;
                menu_hand = hand;
                set_selection_list({menu_key});
                return true;
            }
        }
        else if(move && (menu_hover_key != 0u))
        {
            menu_hover_key = 0u;
            invalidate();
        }

        return false;
    }

    auto row = *found;
    auto item = dynamic_pointer_cast<menuitem>(get_preview_control(row.key));

    if(!item)
    {
        return false;
    }

    if(move)
    {
        menu_hover_hand = hand;

        if(menu_hover_key != row.key)
        {
            menu_hover_key = row.key;

            if(!menu_path.empty() && !item->get_separator())
            {
                menu_switched_key = (row.header && (menu_path.front() != row.key)) ? row.key : uint64_t{0u};
                menu_path.resize(min(menu_path.size(), row.depth));

                if(!document->get_node(row.key).child_list.empty())
                {
                    menu_path.push_back(row.key);
                }
            }

            invalidate();
        }

        return true;
    }

    if(down)
    {
        bool toggle_closed = (row.header && (!menu_path.empty() && (menu_path.front() == row.key))) && (menu_switched_key != row.key);
        menu_switched_key = 0u;
        menu_pressed = true;
        menu_hand = hand;
        menu_hover_key = row.key;
        menu_hover_hand = hand;
        set_selection_list({row.key});

        if(toggle_closed)
        {
            close_menu();
        }
        else
        {
            menu_path.resize(min(menu_path.size(), row.depth));

            if(!document->get_node(row.key).child_list.empty() && !item->get_separator())
            {
                menu_path.push_back(row.key);
            }

            invalidate();
        }

        return true;
    }

    return true;
}

void design_surface::render_menu(render_context &context) const
{
    uint64_t key = get_menu_key();

    if(key == 0u)
    {
        return;
    }

    auto bar = preview->get_menu();
    auto layout = get_menu_layout();

    auto draw_row = [&](const menu_row_t &row)
    {
        auto item = dynamic_pointer_cast<menuitem>(get_preview_control(row.key));

        if(!item)
        {
            return;
        }

        const auto &rectangle = row.rectangle;
        context.push_clip(rectangle);

        if(item->get_separator())
        {
            double top = rectangle.top + (rectangle.height * 0.5);
            context.draw_line(rectangle.left + MENU_TEXT_PADDING, top, (rectangle.left + rectangle.width) - MENU_TEXT_PADDING, top, render_style::ITEM_LIST_OUTLINE_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
        }
        else
        {
            bool highlighted = (menu_hover_key == row.key) || (ranges::find(menu_path, row.key) != menu_path.end());

            if(highlighted)
            {
                context.fill(rectangle, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
            }

            uint32_t color = item->get_enabled() ? render_style::TEXT_FOREGROUND_COLOR : render_style::get_disabled_color(render_style::TEXT_FOREGROUND_COLOR);
            double left = rectangle.left + MENU_TEXT_PADDING;

            if(item->get_icon())
            {
                double size = min(MENU_ICON_EXTENT, rectangle.height);
                context.draw_image(*item->get_icon(), render_rectangle_t{left, rectangle.top + ((rectangle.height - size) * 0.5), size, size});
            }
            else if(!row.header && item->get_checked())
            {
                context.draw_text(U"✓", bar->get_font(), render_rectangle_t{left, rectangle.top, MENU_ICON_EXTENT, rectangle.height}, color, true);
            }

            if(!row.header || item->get_icon())
            {
                left += MENU_ICON_EXTENT;
            }

            double right = max(left, (rectangle.left + rectangle.width) - MENU_TEXT_PADDING);

            if(!row.header)
            {
                right = max(left, right - MENU_ICON_EXTENT);

                if(!document->get_node(row.key).child_list.empty())
                {
                    context.draw_text(U"▶", bar->get_font(), render_rectangle_t{right, rectangle.top, MENU_ICON_EXTENT, rectangle.height}, color, true);
                }

                if(!item->get_shortcut().empty())
                {
                    double width = min(measure_menu_text(item->get_shortcut(), bar->get_font()), max(0.0, right - left));
                    context.draw_text(item->get_shortcut(), bar->get_font(), render_rectangle_t{right - width, rectangle.top, width, rectangle.height}, color);
                    right = max(left, (right - width) - MENU_TEXT_PADDING);
                }
            }

            context.draw_text(get_menu_label(item->get_text()), bar->get_font(), render_rectangle_t{left, rectangle.top, max(0.0, right - left), rectangle.height}, color);
        }

        context.pop_clip();
    };

    for(const auto &row : layout.row_list)
    {
        if(row.header && ((row.key == menu_hover_key) || (ranges::find(menu_path, row.key) != menu_path.end())))
        {
            draw_row(row);
        }
    }

    for(size_t index = 0u;index < layout.popup_list.size();index++)
    {
        const auto &rectangle = layout.popup_list[index];
        context.push_clip(rectangle);
        context.fill(rectangle, bar->get_background_color());

        for(const auto &row : layout.row_list)
        {
            if(row.depth == (index + 1u))
            {
                draw_row(row);
            }
        }

        context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
        context.pop_clip();
    }
}

void design_surface::close_menu()
{
    if(!menu_path.empty() || (menu_hover_key != 0u))
    {
        menu_path.clear();
        menu_hover_key = 0u;
        menu_switched_key = 0u;
        invalidate();
    }
}

double design_surface::snap_coordinate(double value) const
{
    return round(value / GRID_STEP) * GRID_STEP;
}

double design_surface::snap_drag_coordinate(double value, double previous) const
{
    double threshold = (GRID_STEP * 0.5) + SNAP_HYSTERESIS;
    return (abs(value - previous) <= threshold) ? previous : snap_coordinate(value);
}

vec3_t design_surface::get_pointer_point(const control_input_event_args_t &event) const
{
    auto rectangle = designer_render_context::get_unclipped_rectangle(*this);
    double left = event.has_position ? event.left : rectangle.left;
    double top = event.has_position ? event.top : rectangle.top;
    return vec3_t{((left - rectangle.left) - MARGIN) / zoom, ((top - rectangle.top) - MARGIN) / zoom, 0.0};
}

render_rectangle_t design_surface::get_node_rectangle(uint64_t key) const
{
    auto item = get_preview_control(key);

    if(!item)
    {
        return {};
    }

    return designer_render_context::get_unclipped_rectangle(*item);
}

render_rectangle_t design_surface::get_node_content_rectangle(uint64_t key) const
{
    return (key == document->get_root().key) ? designer_render_context::get_client_rectangle(*preview) : get_node_rectangle(key);
}

render_rectangle_t design_surface::get_resize_handle_rectangle(uint64_t key, size_t index) const
{
    auto rectangle = get_node_rectangle(key);
    const auto &direction = HANDLE_DIRECTION_LIST.at(index);
    double size = HANDLE_SIZE / zoom;
    return render_rectangle_t{(rectangle.left + (rectangle.width * direction.x)) - (size * 0.5), (rectangle.top + (rectangle.height * direction.y)) - (size * 0.5), size, size};
}

render_rectangle_t design_surface::get_selection_clip_rectangle(uint64_t key) const
{
    double margin = MARGIN / zoom;
    auto root = get_node_rectangle(document->get_root().key);
    render_rectangle_t result{-margin, -margin, root.width + (margin * 2.0), root.height + (margin * 2.0)};

    if(key != document->get_root().key)
    {
        result = get_node_content_rectangle(document->get_root().key);
    }

    uint64_t parent_key = document->get_parent_key(key);

    while((parent_key != 0u) && (parent_key != document->get_root().key))
    {
        auto clip = get_node_rectangle(parent_key);

        if(auto panel = dynamic_pointer_cast<scrollpanel>(get_preview_control(parent_key)))
        {
            clip = designer_render_context::get_viewport_rectangle(*panel, clip);
        }

        double right = min(result.left + result.width, clip.left + clip.width);
        double bottom = min(result.top + result.height, clip.top + clip.height);
        result.left = max(result.left, clip.left);
        result.top = max(result.top, clip.top);
        result.width = max(0.0, right - result.left);
        result.height = max(0.0, bottom - result.top);
        parent_key = document->get_parent_key(parent_key);
    }

    return result;
}

uint64_t design_surface::get_hit_node(const design_node_t &node, double left, double top, bool container_only) const
{
    auto item = get_preview_control(node.key);

    if(!item || ((node.key != document->get_root().key) && !item->get_visible()))
    {
        return 0u;
    }

    auto rectangle = container_only ? get_node_content_rectangle(node.key) : get_node_rectangle(node.key);
    bool inside = ((left >= rectangle.left) && (left <= (rectangle.left + rectangle.width))) && ((top >= rectangle.top) && (top <= (rectangle.top + rectangle.height)));

    if(!inside)
    {
        return 0u;
    }

    if(!container_only)
    {
        if(auto owner = dynamic_pointer_cast<window>(item); owner && (owner->get_menu() && owner->get_menu()->get_visible()))
        {
            auto menu_rectangle = designer_render_context::get_menu_area_rectangle(*owner);

            if(((left >= menu_rectangle.left) && (top >= menu_rectangle.top)) && ((left < (menu_rectangle.left + menu_rectangle.width)) && (top < (menu_rectangle.top + menu_rectangle.height))))
            {
                auto found = ranges::find_if(node.child_list, [&](const auto &candidate)
                {
                    return registry->get_registration(candidate.type).node_type == designer_node_type_t::menu;
                });

                if(found != node.child_list.end())
                {
                    return found->key;
                }
            }
        }
    }

    auto container = dynamic_pointer_cast<container_control>(item);

    if(!container_only && (node.key == document->get_root().key))
    {
        auto client = get_node_content_rectangle(node.key);

        if(((left < client.left) || (left >= (client.left + client.width))) || ((top < client.top) || (top >= (client.top + client.height))))
        {
            return node.key;
        }
    }

    if(auto panel = dynamic_pointer_cast<scrollpanel>(container))
    {
        auto viewport = designer_render_context::get_viewport_rectangle(*panel, rectangle);

        if(((left < viewport.left) || (top < viewport.top)) || ((left >= (viewport.left + viewport.width)) || (top >= (viewport.top + viewport.height))))
        {
            return node.key;
        }
    }

    for(auto child = node.child_list.rbegin();child != node.child_list.rend();child++)
    {
        if(registry->get_registration(child->type).node_type == designer_node_type_t::menu)
        {
            continue;
        }

        auto child_instance = get_preview_control(child->key);

        if(container && child_instance)
        {
            auto active_item_list = container->get_active_item_list();

            if(ranges::find(active_item_list, child_instance.get()) == active_item_list.end())
            {
                continue;
            }
        }

        uint64_t found = get_hit_node(*child, left, top, container_only);

        if(found != 0u)
        {
            return found;
        }
    }

    return (!container_only || container) ? node.key : 0u;
}

void design_surface::apply_node(const design_node_t &node, control &item) const
{
    registry->apply_property_map(item, node.property_map, document ? document->get_path().parent_path() : filesystem::path{}, designer_apply_phase_t::before_children);

    if(auto tree = dynamic_cast<treeview *>(&item))
    {
        auto build_tree = [](auto &build, const vector<design_tree_node_t> &description) -> vector<shared_ptr<tree_node>>
        {
            vector<shared_ptr<tree_node>> result;
            result.reserve(description.size());

            for(const auto &entry : description)
            {
                auto node = make_shared<tree_node>(entry.text, entry.expanded, entry.tag);
                node->get_node_list().assign(build(build, entry.child_list));
                result.push_back(move(node));
            }

            return result;
        };

        tree->get_node_list().assign(build_tree(build_tree, node.node_list));
    }

    if(auto list = dynamic_cast<listview *>(&item))
    {
        vector<shared_ptr<listview_column>> column_list;

        for(const auto &column : node.column_list)
        {
            column_list.push_back(make_shared<listview_column>(column.text, column.width));
        }

        list->get_column_list().assign(move(column_list));
        vector<shared_ptr<listview_item>> row_list;

        for(size_t index = 0u;index < node.row_list.size();index++)
        {
            vector<u32string> cell_list;

            for(const auto &cell : node.row_list[index])
            {
                cell_list.push_back(grid::get_value_text(cell));
            }

            row_list.push_back(make_shared<listview_item>(move(cell_list)));
        }

        list->get_item_list().assign(move(row_list));
    }
    else if(auto table = dynamic_cast<grid *>(&item))
    {
        table->set_column_list(node.column_list);
        table->set_row_count(static_cast<uint64_t>(node.row_list.size()));

        for(size_t row = 0u;row < node.row_list.size();row++)
        {
            for(size_t column = 0u;column < node.row_list[row].size();column++)
            {
                table->set_cell_value(static_cast<uint64_t>(row), static_cast<uint64_t>(column), node.row_list[row][column]);
            }
        }
    }

    if(auto bar = dynamic_cast<toolbar *>(&item))
    {
        bar->get_button_list().clear();

        for(const auto &entry : node.button_list)
        {
            auto button = make_shared<toolbar_button>(entry.name);
            button->set_separator(entry.separator);
            button->set_enabled(entry.enabled);
            button->set_tooltip_text(entry.tooltip_text);

            if(!entry.icon.empty() && !entry.separator)
            {
                button->set_icon(drawing_image::load_ico(form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(entry.icon))));
            }

            bar->get_button_list().add(button);
        }
    }
}

shared_ptr<control> design_surface::build_node(const design_node_t &node, bool design_mode)
{
    auto item = registry->create_control(node.type, node.name, design_mode);
    instance_map.emplace(node.key, item);
    apply_node(node, *item);

    for(const auto &child : node.child_list)
    {
        auto child_instance = build_node(child, design_mode);

        if(auto container = dynamic_pointer_cast<container_control>(item))
        {
            registry->add_control(*container, child_instance, {});
        }
        else
        {
            throw designer_error(U"designer_parent", "parent_key is container_control");
        }
    }

    apply_node_after_layout(node, *item, design_mode);
    return item;
}

void design_surface::apply_node_after_layout(const design_node_t &node, control &item, bool design_mode)
{
    auto path = document ? document->get_path().parent_path() : filesystem::path{};

    if(auto tab = dynamic_cast<tabcontrol *>(&item); design_mode && tab)
    {
        auto name = registry->get_property_name(node.type, designer_property_role_t::selection);
        auto property_map = node.property_map;
        int64_t initial = property_map.contains(name) ? property_map.get_property<int64_t>(name) : tab->get_selected_index();
        property_map.remove(name);
        registry->apply_property_map(item, property_map, path, designer_apply_phase_t::after_children);
        auto found = tab_view_map.find(node.key);
        set_tab_view(node.key, *tab, (found == tab_view_map.end()) ? initial : found->second);
        return;
    }

    registry->apply_property_map(item, node.property_map, path, designer_apply_phase_t::after_children);
}

void design_surface::set_tab_view(uint64_t key, tabcontrol &tab, int64_t index)
{
    auto count = static_cast<int64_t>(tab.get_page_list().get_size());
    index = (count == 0) ? int64_t{-1} : clamp(index, int64_t{0}, count - int64_t{1});
    tab_view_map.insert_or_assign(key, index);
    tab.set_selected_index(index);
    invalidate();
}

void design_surface::emit_selection()
{
    event_args_t event;
    on_selection_changed.call(*this, event);
    invalidate();
}

u32string design_surface::get_unique_name(const u32string &type) const
{
    uint64_t number = 1u;

    while(true)
    {
        auto name = (type + U"_") + form_designer_support::convert_str_to_u32str(to_string(number));

        if(!document->contains_name(name))
        {
            return name;
        }

        number++;
    }
}

bool design_surface::get_is_node_visible(uint64_t key) const
{
    if(!document || !document->contains_node(key))
    {
        return false;
    }

    while(key != 0u)
    {
        auto item = get_preview_control(key);

        if(!item || ((key != document->get_root().key) && !item->get_visible()))
        {
            return false;
        }

        uint64_t parent_key = document->get_parent_key(key);

        if(parent_key != 0u)
        {
            auto container = dynamic_pointer_cast<container_control>(get_preview_control(parent_key));

            if(!container)
            {
                return false;
            }

            auto active_item_list = container->get_active_item_list();

            if(ranges::find(active_item_list, item.get()) == active_item_list.end())
            {
                return false;
            }
        }

        key = parent_key;
    }

    return true;
}

uint64_t design_surface::get_marquee_parent(const design_node_t &node, const render_rectangle_t &rectangle) const
{
    auto item = get_preview_control(node.key);

    if((!get_is_node_visible(node.key) || !dynamic_pointer_cast<container_control>(item)) || (registry->get_registration(node.type).node_type == designer_node_type_t::menu))
    {
        return 0u;
    }

    auto bounds = get_node_rectangle(node.key);

    if(((rectangle.left < bounds.left) || (rectangle.top < bounds.top)) || (((rectangle.left + rectangle.width) > (bounds.left + bounds.width)) || ((rectangle.top + rectangle.height) > (bounds.top + bounds.height))))
    {
        return 0u;
    }

    for(auto child = node.child_list.rbegin();child != node.child_list.rend();child++)
    {
        uint64_t found = get_marquee_parent(*child, rectangle);

        if(found != 0u)
        {
            return found;
        }
    }

    return node.key;
}

void design_surface::render_selection(render_context &context, uint64_t key, const render_rectangle_t &full) const
{
    if(!get_is_node_visible(key))
    {
        return;
    }

    const auto &node = document->get_node(key);

    if(registry->get_registration(node.type).node_type == designer_node_type_t::menu)
    {
        return;
    }

    auto selected = get_node_rectangle(key);
    auto clip = get_selection_clip_rectangle(key);
    context.push_clip(render_rectangle_t{(full.left + MARGIN) + (clip.left * zoom), (full.top + MARGIN) + (clip.top * zoom), clip.width * zoom, clip.height * zoom});

    try
    {
        render_rectangle_t outline{(full.left + MARGIN) + (selected.left * zoom), (full.top + MARGIN) + (selected.top * zoom), selected.width * zoom, selected.height * zoom};
        context.outline(outline, SELECTION_COLOR, 2.0);

        if(registry->get_registration(node.type).node_type != designer_node_type_t::page)
        {
            for(size_t index = 0u;index < HANDLE_DIRECTION_LIST.size();index++)
            {
                auto handle = get_resize_handle_rectangle(key, index);
                context.fill(render_rectangle_t{(full.left + MARGIN) + (handle.left * zoom), (full.top + MARGIN) + (handle.top * zoom), handle.width * zoom, handle.height * zoom}, SELECTION_COLOR);
            }
        }
    }
    catch(...)
    {
        context.pop_clip();
        throw;
    }

    context.pop_clip();
}

void design_surface::reset_drag_state()
{
    drag_mode = drag_mode_t::none;
    active_hand.clear();
    drag_rectangle_map.clear();
    resize_handle = -1;
    owns_transaction = false;
    drag_threshold_crossed = false;
    snapped_drag_x = 0.0;
    snapped_drag_y = 0.0;
    marquee_parent_key = 0u;
    pending_click_key = 0u;
    extend_selection = false;
    drag_selection_list.clear();
}

void design_surface::report_error(const exception &error)
{
    render_error_event_args_t event{{}, easyvrui::get_error_message(error)};
    on_error.call(*this, event);
}

void design_surface::refresh_extent()
{
    if(preview && (dynamic_cast<scrollpanel *>(get_parent()) != nullptr))
    {
        auto extent = get_rect();
        auto panel = static_cast<scrollpanel *>(get_parent());
        auto parent_rectangle = panel->get_rect();
        auto viewport = designer_render_context::get_viewport_rectangle(*panel, render_rectangle_t{0.0, 0.0, static_cast<double>(parent_rectangle.width), static_cast<double>(parent_rectangle.height)});
        auto bounds = preview->get_absolute_rectangle();
        extent.width = max(convert_to_design_coordinate(viewport.width), convert_to_design_coordinate(ceil((static_cast<double>(bounds.width) * zoom) + (MARGIN * 2.0))));
        extent.height = max(convert_to_design_coordinate(viewport.height), convert_to_design_coordinate(ceil((static_cast<double>(bounds.height) * zoom) + (MARGIN * 2.0))));
        set_rect(extent);
    }
}

void design_surface::update_rectangle(uint64_t key, const rectangle_t &rectangle)
{
    auto item = get_preview_control(key);

    if(item && (item->get_rect() == rectangle))
    {
        return;
    }

    document->set_property(key, registry->get_property_name(document->get_node(key).type, designer_property_role_t::geometry), rectangle);

    if(item)
    {
        item->set_rect(rectangle);
    }

    if(key == document->get_root().key)
    {
        refresh_extent();
    }
}

void design_surface::begin_drag(control_input_event_args_t &event)
{
    if((!document || !preview) || (drag_mode != drag_mode_t::none))
    {
        return;
    }

    if(document->get_transaction_active())
    {
        return;
    }

    drag_threshold_crossed = false;
    snapped_drag_x = 0.0;
    snapped_drag_y = 0.0;
    drag_selection_list = selection_list;
    drag_start = get_pointer_point(event);
    drag_current = drag_start;
    active_hand = event.hand;
    resize_handle = -1;
    drag_rectangle_map.clear();
    extend_selection = event.ctrl || event.shift;
    uint64_t hit = get_hit_node(document->get_root(), drag_start.x, drag_start.y, false);

    if(auto tab = dynamic_pointer_cast<tabcontrol>(get_preview_control(hit)); tab && tool_type.empty())
    {
        auto rectangle = get_node_rectangle(hit);

        if(auto index = tab->get_header_index_at(drag_start.x - rectangle.left, drag_start.y - rectangle.top))
        {
            set_tab_view(hit, *tab, *index);
            set_selection_list({hit});
            reset_drag_state();
            return;
        }
    }

    if(!tool_type.empty())
    {
        uint64_t parent_key = get_hit_node(document->get_root(), drag_start.x, drag_start.y, true);

        if(parent_key == 0u)
        {
            return;
        }

        auto parent_instance = get_preview_control(parent_key);

        if(auto container = dynamic_pointer_cast<container_control>(parent_instance); container && registry->get_selected_control(*container))
        {
            for(const auto &node : document->get_node(parent_key).child_list)
            {
                if(get_preview_control(node.key).get() == registry->get_selected_control(*container))
                {
                    parent_key = node.key;
                    break;
                }
            }
        }

        document->begin_transaction();
        owns_transaction = true;
        uint64_t key = document->add_control(parent_key, tool_type, get_unique_name(tool_type));

        if(registry->get_registration(tool_type).node_type == designer_node_type_t::page_container)
        {
            auto container = dynamic_pointer_cast<container_control>(create_control_preview(tool_type));
            const auto &page_type = registry->get_registration(tool_type).default_child_type;
            auto page_name = get_unique_name(page_type);
            document->add_control(key, page_type, page_name, registry->get_registration(container->get_type()).collection_name, page_name);
        }

        auto parent_rectangle = get_node_content_rectangle(parent_key);
        rectangle_t rectangle{convert_to_design_coordinate(snap_coordinate(drag_start.x - parent_rectangle.left)), convert_to_design_coordinate(snap_coordinate(drag_start.y - parent_rectangle.top)), DEFAULT_CONTROL_WIDTH, DEFAULT_CONTROL_HEIGHT};
        document->set_property(key, registry->get_property_name(document->get_node(key).type, designer_property_role_t::geometry), rectangle);
        selection_list = {key};
        drag_rectangle_map.emplace(key, rectangle);
        drag_mode = drag_mode_t::create;
        rebuild_preview();
        emit_selection();
        return;
    }

    if((!extend_selection && (selection_list.size() == 1u)) && get_is_node_visible(selection_list.front()))
    {
        auto node_type = registry->get_registration(document->get_node(selection_list.front()).type).node_type;

        if((node_type != designer_node_type_t::menu) && (node_type != designer_node_type_t::page))
        {
            auto rectangle = get_node_rectangle(selection_list.front());
            auto clip = get_selection_clip_rectangle(selection_list.front());
            bool inside = ((drag_start.x >= rectangle.left) && (drag_start.x <= (rectangle.left + rectangle.width))) && ((drag_start.y >= rectangle.top) && (drag_start.y <= (rectangle.top + rectangle.height)));
            double padding = inside ? 0.0 : (HANDLE_HIT_PADDING / zoom);
            double closest_distance = numeric_limits<double>::max();

            for(size_t index = 0u;index < HANDLE_DIRECTION_LIST.size();index++)
            {
                auto handle = get_resize_handle_rectangle(selection_list.front(), index);

                if((((drag_start.x >= clip.left) && (drag_start.y >= clip.top)) && ((drag_start.x <= (clip.left + clip.width)) && (drag_start.y <= (clip.top + clip.height)))) && (((drag_start.x >= (handle.left - padding)) && (drag_start.x <= ((handle.left + handle.width) + padding))) && ((drag_start.y >= (handle.top - padding)) && (drag_start.y <= ((handle.top + handle.height) + padding)))))
                {
                    double distance = hypot(drag_start.x - (handle.left + (handle.width * 0.5)), drag_start.y - (handle.top + (handle.height * 0.5)));

                    if(distance < closest_distance)
                    {
                        closest_distance = distance;
                        resize_handle = static_cast<int64_t>(index);
                    }
                }
            }
        }
    }

    bool in_group = (!extend_selection && (selection_list.size() > 1u)) && (ranges::find(selection_list, hit) != selection_list.end());
    auto hit_control = get_preview_control(hit);
    bool movable_container = ((dynamic_pointer_cast<panel>(hit_control) || dynamic_pointer_cast<scrollpanel>(hit_control)) || dynamic_pointer_cast<tabcontrol>(hit_control)) || dynamic_pointer_cast<tabpage>(hit_control);

    if((resize_handle < 0) && ((hit == document->get_root().key) || (((!extend_selection && !in_group) && !movable_container) && dynamic_pointer_cast<container_control>(hit_control))))
    {
        marquee_parent_key = hit;
        drag_mode = drag_mode_t::marquee;
        invalidate();
        return;
    }

    if((resize_handle < 0) && (hit != 0u))
    {
        if(extend_selection)
        {
            erase(selection_list, document->get_root().key);

            if(ranges::find(selection_list, hit) == selection_list.end())
            {
                selection_list.push_back(hit);
            }
            else
            {
                erase(selection_list, hit);
            }
        }
        else if(ranges::find(selection_list, hit) == selection_list.end())
        {
            selection_list = {hit};
        }

        emit_selection();

        if(registry->get_registration(document->get_node(hit).type).node_type == designer_node_type_t::menu)
        {
            return;
        }

        if(in_group)
        {
            pending_click_key = hit;
        }
    }
    else if((resize_handle < 0) && (hit == 0u))
    {
        if(!extend_selection)
        {
            set_selection_list({});
        }

        drag_mode = drag_mode_t::marquee;
        invalidate();
        return;
    }

    for(uint64_t key : selection_list)
    {
        if(registry->get_registration(document->get_node(key).type).node_type == designer_node_type_t::page)
        {
            if((extend_selection || (key != hit)) || (selection_list.size() != 1u))
            {
                continue;
            }

            key = document->get_parent_key(key);
        }

        auto item = get_preview_control(key);

        if(item)
        {
            drag_rectangle_map.emplace(key, item->get_rect());
        }
    }

    drag_mode = (resize_handle >= 0) ? drag_mode_t::resize : drag_mode_t::move;
    document->begin_transaction();
    owns_transaction = true;
}

void design_surface::update_drag(const control_input_event_args_t &event)
{
    if(drag_mode == drag_mode_t::none)
    {
        return;
    }

    drag_current = get_pointer_point(event);

    if((drag_mode == drag_mode_t::move) || (drag_mode == drag_mode_t::resize))
    {
        if(!drag_threshold_crossed)
        {
            if((hypot(drag_current.x - drag_start.x, drag_current.y - drag_start.y) * zoom) < DRAG_START_DISTANCE)
            {
                return;
            }

            drag_threshold_crossed = true;
        }
    }

    snapped_drag_x = snap_drag_coordinate(drag_current.x - drag_start.x, snapped_drag_x);
    snapped_drag_y = snap_drag_coordinate(drag_current.y - drag_start.y, snapped_drag_y);
    double dx = snapped_drag_x;
    double dy = snapped_drag_y;

    if(drag_mode == drag_mode_t::marquee)
    {
        invalidate();
        return;
    }

    auto get_is_move_target = [this](uint64_t key)
    {
        if(key == document->get_root().key)
        {
            return false;
        }

        for(uint64_t parent = document->get_parent_key(key);parent != 0u;parent = document->get_parent_key(parent))
        {
            if(drag_rectangle_map.contains(parent))
            {
                return false;
            }
        }

        return true;
    };

    if(drag_mode == drag_mode_t::move)
    {
        for(const auto &[key, rectangle] : drag_rectangle_map)
        {
            if(get_is_move_target(key))
            {
                dx = max(dx, -static_cast<double>(rectangle.left));
                dy = max(dy, -static_cast<double>(rectangle.top));
            }
        }
    }

    for(const auto &[key, original] : drag_rectangle_map)
    {
        auto rectangle = original;

        if(drag_mode == drag_mode_t::create)
        {
            if((dx != 0.0) || (dy != 0.0))
            {
                rectangle.left = static_cast<uint64_t>(max(0.0, static_cast<double>(original.left) + min(0.0, dx)));
                rectangle.top = static_cast<uint64_t>(max(0.0, static_cast<double>(original.top) + min(0.0, dy)));
                rectangle.width = static_cast<uint64_t>(max(static_cast<double>(MINIMUM_DIMENSION), ((static_cast<double>(original.left) + abs(dx)) - static_cast<double>(rectangle.left)) + min(0.0, dx)));
                rectangle.height = static_cast<uint64_t>(max(static_cast<double>(MINIMUM_DIMENSION), ((static_cast<double>(original.top) + abs(dy)) - static_cast<double>(rectangle.top)) + min(0.0, dy)));
            }
        }
        else if(drag_mode == drag_mode_t::move)
        {
            if(!get_is_move_target(key))
            {
                continue;
            }

            rectangle.left = static_cast<uint64_t>(max(0.0, static_cast<double>(original.left) + dx));
            rectangle.top = static_cast<uint64_t>(max(0.0, static_cast<double>(original.top) + dy));
        }
        else
        {
            bool left = ((resize_handle == 0) || (resize_handle == 6)) || (resize_handle == 7);
            bool right = ((resize_handle == 2) || (resize_handle == 3)) || (resize_handle == 4);
            bool top = ((resize_handle == 0) || (resize_handle == 1)) || (resize_handle == 2);
            bool bottom = ((resize_handle == 4) || (resize_handle == 5)) || (resize_handle == 6);

            if(left)
            {
                double next = clamp(static_cast<double>(original.left) + dx, 0.0, static_cast<double>((original.left + original.width) - min(original.width, MINIMUM_DIMENSION)));
                rectangle.left = static_cast<uint64_t>(next);
                rectangle.width = (original.left + original.width) - rectangle.left;
            }
            else if(right)
            {
                rectangle.width = static_cast<uint64_t>(max(static_cast<double>(MINIMUM_DIMENSION), static_cast<double>(original.width) + dx));
            }

            if(top)
            {
                double next = clamp(static_cast<double>(original.top) + dy, 0.0, static_cast<double>((original.top + original.height) - min(original.height, MINIMUM_DIMENSION)));
                rectangle.top = static_cast<uint64_t>(next);
                rectangle.height = (original.top + original.height) - rectangle.top;
            }
            else if(bottom)
            {
                rectangle.height = static_cast<uint64_t>(max(static_cast<double>(MINIMUM_DIMENSION), static_cast<double>(original.height) + dy));
            }

            if(key == document->get_root().key)
            {
                if(left)
                {
                    rectangle.width = convert_to_design_coordinate(max(static_cast<double>(MINIMUM_DIMENSION), static_cast<double>(original.width) - dx));
                }

                if(top)
                {
                    rectangle.height = convert_to_design_coordinate(max(static_cast<double>(MINIMUM_DIMENSION), static_cast<double>(original.height) - dy));
                }

                rectangle.left = 0u;
                rectangle.top = 0u;
            }
        }

        update_rectangle(key, rectangle);
    }

    invalidate();
}

void design_surface::finish_drag()
{
    if(drag_mode == drag_mode_t::none)
    {
        return;
    }

    if(document && (drag_mode == drag_mode_t::marquee))
    {
        double left = min(drag_start.x, drag_current.x);
        double top = min(drag_start.y, drag_current.y);
        double right = max(drag_start.x, drag_current.x);
        double bottom = max(drag_start.y, drag_current.y);
        vector<uint64_t> selected = extend_selection ? drag_selection_list : vector<uint64_t>{};

        for(const auto &[key, item] : instance_map)
        {
            const auto &node = document->get_node(key);

            if((((key == document->get_root().key) || (key == marquee_parent_key)) || !get_is_node_visible(key)) || (registry->get_registration(node.type).node_type == designer_node_type_t::menu))
            {
                continue;
            }

            if(marquee_parent_key != 0u)
            {
                uint64_t parent_key = document->get_parent_key(key);

                while((parent_key != 0u) && (parent_key != marquee_parent_key))
                {
                    parent_key = document->get_parent_key(parent_key);
                }

                if(parent_key == 0u)
                {
                    continue;
                }
            }

            auto rectangle = get_node_rectangle(key);
            auto clip = get_selection_clip_rectangle(key);
            double visible_right = min(rectangle.left + rectangle.width, clip.left + clip.width);
            double visible_bottom = min(rectangle.top + rectangle.height, clip.top + clip.height);
            rectangle.left = max(rectangle.left, clip.left);
            rectangle.top = max(rectangle.top, clip.top);

            if(((rectangle.left >= left) && (rectangle.top >= top)) && (((visible_right > rectangle.left) && (visible_bottom > rectangle.top)) && ((visible_right <= right) && (visible_bottom <= bottom))))
            {
                if(ranges::find(selected, key) == selected.end())
                {
                    selected.push_back(key);
                }
            }
        }

        if(selected.empty() && !extend_selection)
        {
            uint64_t parent_key = get_marquee_parent(document->get_root(), render_rectangle_t{left, top, right - left, bottom - top});

            if(parent_key != 0u)
            {
                selected.push_back(parent_key);
            }
        }

        ranges::sort(selected);
        set_selection_list(move(selected));
    }

    bool committed = false;

    if((document && owns_transaction) && document->get_transaction_active())
    {
        committed = document->commit_transaction();
    }

    uint64_t clicked = drag_threshold_crossed ? 0u : pending_click_key;
    reset_drag_state();

    if(clicked != 0u)
    {
        set_selection_list({clicked});
    }

    if(committed)
    {
        event_args_t event;
        on_design_changed.call(*this, event);
    }

    invalidate();
}

design_surface::design_surface(const u32string &name) : control(name)
{
    set_background_color(CANVAS_COLOR);
}

design_surface::~design_surface()
{
    if((document && owns_transaction) && document->get_transaction_active())
    {
        try
        {
            document->rollback_transaction();
        }
        catch(...)
        {
        }
    }
}

bool design_surface::is_focusable() const
{
    return true;
}

void design_surface::set_document(shared_ptr<design_document> value, shared_ptr<designer_control_registry> factory)
{
    cancel_interaction();
    auto previous_document = document;
    auto previous_registry = registry;
    auto previous_selection = selection_list;
    auto previous_preview = preview;
    auto previous_map = instance_map;
    auto previous_tab_view_map = tab_view_map;
    document = move(value);
    registry = move(factory);
    selection_list.clear();

    if(document != previous_document)
    {
        instance_map.clear();
        tab_view_map.clear();
    }

    try
    {
        rebuild_preview();

        if(document)
        {
            selection_list.push_back(document->get_root().key);
        }

        emit_selection();
    }
    catch(...)
    {
        document = move(previous_document);
        registry = move(previous_registry);
        selection_list = move(previous_selection);
        preview = move(previous_preview);
        instance_map = move(previous_map);
        tab_view_map = move(previous_tab_view_map);
        throw;
    }
}

const shared_ptr<design_document> &design_surface::get_document() const
{
    return document;
}

const vector<uint64_t> &design_surface::get_selection_list() const
{
    return selection_list;
}

render_rectangle_t design_surface::get_design_rectangle() const
{
    auto bounds = preview ? preview->get_absolute_rectangle() : rectangle_t{};
    return render_rectangle_t{MARGIN, MARGIN, static_cast<double>(bounds.width) * zoom, static_cast<double>(bounds.height) * zoom};
}

void design_surface::set_selection_list(vector<uint64_t> value)
{
    vector<uint64_t> selected;
    unordered_set<uint64_t> seen;

    for(uint64_t key : value)
    {
        if((document && document->contains_node(key)) && seen.insert(key).second)
        {
            selected.push_back(key);
        }
    }

    if(document && (selected.size() > 1u))
    {
        erase(selected, document->get_root().key);
    }

    if(selected != selection_list)
    {
        selection_list = move(selected);
        emit_selection();
    }
}

void design_surface::reveal_node(uint64_t key)
{
    if(!document || !document->contains_node(key))
    {
        return;
    }

    for(uint64_t parent_key = document->get_parent_key(key);parent_key != 0u;parent_key = document->get_parent_key(key))
    {
        if(auto tab = dynamic_pointer_cast<tabcontrol>(get_preview_control(parent_key)))
        {
            auto &child_list = document->get_node(parent_key).child_list;
            auto found = ranges::find(child_list, key, &design_node_t::key);

            if(found != child_list.end())
            {
                set_tab_view(parent_key, *tab, static_cast<int64_t>(distance(child_list.begin(), found)));
            }
        }

        key = parent_key;
    }
}

void design_surface::set_tool_type(const u32string &value)
{
    if(tool_type != value)
    {
        cancel_interaction();
        tool_type = value;
    }
}

shared_ptr<control> design_surface::create_control_preview(const u32string &type) const
{
    FORM_DESIGNER_REQUIRE(registry != nullptr, error_key_t::control_required, "designer_registry");
    auto item = registry->create_control(type, U"toolbox_preview");
    item->set_rect(rectangle_t{0u, 0u, DEFAULT_CONTROL_WIDTH, DEFAULT_CONTROL_HEIGHT});

    if(auto tab = dynamic_pointer_cast<tabcontrol>(item))
    {
        registry->add_control(*tab, registry->create_control(registry->get_registration(type).default_child_type, U"tabpage_1"), U"tabpage_1");
    }

    return item;
}

bool design_surface::get_control_placement(const u32string &type, double local_left, double local_top, uint64_t &parent_key, rectangle_t &rectangle) const
{
    parent_key = 0u;
    rectangle = {};

    if(((!document || !registry) || !preview) || ((!registry->contains(type) || document->get_transaction_active()) || (!isfinite(local_left) || !isfinite(local_top))))
    {
        return false;
    }

    if(!preview->get_rect().width || !preview->get_rect().height)
    {
        return false;
    }

    double left = (local_left - MARGIN) / zoom;
    double top = (local_top - MARGIN) / zoom;
    parent_key = get_hit_node(document->get_root(), left, top, true);

    if(parent_key == 0u)
    {
        return false;
    }

    auto parent_instance = get_preview_control(parent_key);

    if(auto container = dynamic_pointer_cast<container_control>(parent_instance); container && registry->get_selected_control(*container))
    {
        for(const auto &node : document->get_node(parent_key).child_list)
        {
            if(get_preview_control(node.key).get() == registry->get_selected_control(*container))
            {
                parent_key = node.key;
                break;
            }
        }
    }

    auto parent_rectangle = get_node_content_rectangle(parent_key);
    auto container = dynamic_pointer_cast<container_control>(get_preview_control(parent_key));

    if((((!container || (registry->get_registration(type).node_type == designer_node_type_t::surface)) || (registry->get_registration(type).node_type == designer_node_type_t::menu)) || (registry->get_registration(type).node_type == designer_node_type_t::menu)) || ((registry->get_registration(type).node_type == designer_node_type_t::page) != (dynamic_pointer_cast<tabcontrol>(container) != nullptr)))
    {
        parent_key = 0u;
        return false;
    }

    rectangle = rectangle_t{convert_to_design_coordinate(snap_coordinate(left - parent_rectangle.left)), convert_to_design_coordinate(snap_coordinate(top - parent_rectangle.top)), DEFAULT_CONTROL_WIDTH, DEFAULT_CONTROL_HEIGHT};
    return true;
}

bool design_surface::create_control_at(const u32string &type, double local_left, double local_top)
{
    uint64_t parent_key = 0u;
    rectangle_t rectangle;

    if(!get_control_placement(type, local_left, local_top, parent_key, rectangle))
    {
        return false;
    }

    document->begin_transaction();

    try
    {
        uint64_t key = document->add_control(parent_key, type, get_unique_name(type));

        if(registry->get_registration(type).node_type == designer_node_type_t::page_container)
        {
            auto container = dynamic_pointer_cast<container_control>(create_control_preview(type));
            const auto &page_type = registry->get_registration(type).default_child_type;
            auto page_name = get_unique_name(page_type);
            document->add_control(key, page_type, page_name, registry->get_registration(container->get_type()).collection_name, page_name);
        }

        document->set_property(key, registry->get_property_name(document->get_node(key).type, designer_property_role_t::geometry), rectangle);
        selection_list = {key};
        rebuild_preview();
        emit_selection();

        if(!document->commit_transaction())
        {
            if(document->get_transaction_active())
            {
                document->rollback_transaction();
            }

            rebuild_preview();
            return false;
        }

        event_args_t event;
        on_design_changed.call(*this, event);
        invalidate();
        return true;
    }
    catch(...)
    {
        if(document->get_transaction_active())
        {
            document->rollback_transaction();
        }

        rebuild_preview();
        throw;
    }
}

void design_surface::set_zoom(double value)
{
    FORM_DESIGNER_REQUIRE(isfinite(value), error_key_t::finite_number_required, "zoom");
    double next = clamp(value, MINIMUM_ZOOM, MAXIMUM_ZOOM);

    if(next != zoom)
    {
        cancel_interaction();
        zoom = next;
    }

    invalidate();
}

double design_surface::get_zoom() const
{
    return zoom;
}

void design_surface::cancel_interaction()
{
    close_menu();
    menu_pressed = false;
    menu_hand.clear();
    auto hand = active_hand;
    auto selected = drag_selection_list;
    bool rollback = (document && owns_transaction) && document->get_transaction_active();
    reset_drag_state();
    cancel_pointer_capture(hand);

    if(rollback)
    {
        document->rollback_transaction();
        rebuild_preview();
        set_selection_list(move(selected));
    }

    invalidate();
}

void design_surface::rebuild_preview()
{
    auto previous = preview;
    auto previous_map = move(instance_map);
    auto previous_tab_view_map = tab_view_map;
    preview.reset();
    instance_map.clear();

    try
    {
        if(document && registry)
        {
            preview = dynamic_pointer_cast<window>(build_node(document->get_root()));
            FORM_DESIGNER_REQUIRE(preview != nullptr, error_key_t::property_type_mismatch, "designer_root_window");

            for(const auto &[key, item] : previous_map)
            {
                if(auto previous_panel = dynamic_pointer_cast<scrollpanel>(item))
                {
                    if(auto panel = dynamic_pointer_cast<scrollpanel>(get_preview_control(key)))
                    {
                        designer_render_context::restore_scroll_position(*panel, *previous_panel);
                    }
                }
            }
        }
    }
    catch(...)
    {
        preview = move(previous);
        instance_map = move(previous_map);
        tab_view_map = move(previous_tab_view_map);
        throw;
    }

    erase_if(tab_view_map, [this](const auto &entry)
    {
        return !instance_map.contains(entry.first);
    });

    vector<uint64_t> selected;

    for(uint64_t key : selection_list)
    {
        if(document && document->contains_node(key))
        {
            selected.push_back(key);
        }
    }

    set_selection_list(move(selected));
    refresh_extent();
    invalidate();
}

void design_surface::refresh_node(uint64_t key)
{
    auto item = get_preview_control(key);

    if(item && document)
    {
        const auto &node = document->get_node(key);
        apply_node(node, *item);
        apply_node_after_layout(node, *item, true);
    }

    refresh_extent();
    invalidate();
}

shared_ptr<control> design_surface::get_preview_control(uint64_t key) const
{
    auto found = instance_map.find(key);
    return (found == instance_map.end()) ? shared_ptr<control>{} : found->second;
}

shared_ptr<window> design_surface::create_preview_window(unordered_map<uint64_t, weak_ptr<control>> *runtime_control_map) const
{
    design_surface temporary(U"control_design_surface_preview_builder");
    temporary.document = document;
    temporary.registry = registry;
    FORM_DESIGNER_REQUIRE(document != nullptr, error_key_t::control_required, "designer_document");
    auto runtime_window = dynamic_pointer_cast<window>(temporary.build_node(document->get_root(), false));

    if(runtime_control_map)
    {
        unordered_map<uint64_t, weak_ptr<control>> result;
        result.reserve(temporary.instance_map.size());

        for(const auto &[key, item] : temporary.instance_map)
        {
            result.emplace(key, item);
        }

        *runtime_control_map = move(result);
    }

    return runtime_window;
}

void design_surface::nudge_selection(double dx, double dy)
{
    if((!document || selection_list.empty()) || document->get_transaction_active())
    {
        return;
    }

    vector<uint64_t> target_list;

    for(uint64_t key : selection_list)
    {
        const auto &node = document->get_node(key);
        auto node_type = registry->get_registration(node.type).node_type;

        if(((key == document->get_root().key) || (node_type == designer_node_type_t::menu)) || (node_type == designer_node_type_t::page))
        {
            continue;
        }

        uint64_t parent_key = document->get_parent_key(key);

        while((parent_key != 0u) && (ranges::find(selection_list, parent_key) == selection_list.end()))
        {
            parent_key = document->get_parent_key(parent_key);
        }

        if(parent_key == 0u)
        {
            target_list.push_back(key);
            auto rectangle = get_preview_control(key)->get_rect();
            dx = max(dx, -static_cast<double>(rectangle.left));
            dy = max(dy, -static_cast<double>(rectangle.top));
        }
    }

    if(target_list.empty() || ((dx == 0.0) && (dy == 0.0)))
    {
        return;
    }

    document->begin_transaction();

    try
    {
        for(uint64_t key : target_list)
        {
            auto rectangle = get_preview_control(key)->get_rect();
            rectangle.left = convert_to_design_coordinate(static_cast<double>(rectangle.left) + dx);
            rectangle.top = convert_to_design_coordinate(static_cast<double>(rectangle.top) + dy);
            update_rectangle(key, rectangle);
        }

        if(document->commit_transaction())
        {
            event_args_t changed;
            on_design_changed.call(*this, changed);
        }
    }
    catch(...)
    {
        if(document->get_transaction_active())
        {
            document->rollback_transaction();
            rebuild_preview();
        }

        throw;
    }

    invalidate();
}

void design_surface::process_input(control_input_event_args_t &event)
{
    try
    {
        control::process_input(event);

        if(process_menu_input(event))
        {
            event.handled = true;
            return;
        }

        if(event.type == control_input_type_t::pointer_down)
        {
            begin_drag(event);
        }
        else if((event.type == control_input_type_t::pointer_move) || (event.type == control_input_type_t::pointer_up))
        {
            auto hand = event.hand;

            if((drag_mode != drag_mode_t::none) && (hand == active_hand))
            {
                if(event.type == control_input_type_t::pointer_move)
                {
                    update_drag(event);
                }
                else
                {
                    if(event.cancelled)
                    {
                        cancel_interaction();
                    }
                    else
                    {
                        update_drag(event);
                        finish_drag();
                    }
                }
            }
        }
        else if((event.type == control_input_type_t::key_down) && !event.key.empty())
        {
            auto key = parse_keyboard_key(event.key);
            bool ctrl = event.ctrl;
            bool alt = event.alt;
            bool meta = event.meta;

            if(((ctrl && !alt) && !meta) && (((key == keyboard_key_t::left) || (key == keyboard_key_t::right)) || ((key == keyboard_key_t::up) || (key == keyboard_key_t::down))))
            {
                nudge_selection((key == keyboard_key_t::left) ? -GRID_STEP : ((key == keyboard_key_t::right) ? GRID_STEP : 0.0), (key == keyboard_key_t::up) ? -GRID_STEP : ((key == keyboard_key_t::down) ? GRID_STEP : 0.0));
                event.handled = true;
            }
            else if((key == keyboard_key_t::delete_key) && command_handler)
            {
                cancel_interaction();
                command_handler(U"remove");
                event.handled = true;
            }
            else if(key == keyboard_key_t::escape)
            {
                cancel_interaction();
                tool_type.clear();
                event.handled = true;
            }
        }
    }
    catch(const exception &error)
    {
        try
        {
            cancel_interaction();
        }
        catch(...)
        {
        }

        report_error(error);
    }

    if(((((event.type == control_input_type_t::pointer_enter) || (event.type == control_input_type_t::pointer_leave)) || (event.type == control_input_type_t::pointer_move)) || (event.type == control_input_type_t::pointer_down)) || (event.type == control_input_type_t::pointer_up))
    {
        event.handled = true;
    }
}

void design_surface::render(render_context &context) const
{
    auto rectangle = context.get_rectangle(*this);
    auto full = designer_render_context::get_unclipped_rectangle(*this);
    context.fill(rectangle, CANVAS_COLOR);
    context.push_clip(rectangle);

    try
    {
        if(preview)
        {
            designer_render_context renderer(context, full.left + MARGIN, full.top + MARGIN, zoom, language.get_text(U"control_screen"));
            renderer.render_window(*preview);

            for(uint64_t key : selection_list)
            {
                render_selection(context, key, full);
            }

            render_menu(renderer);
        }

        if(drag_mode == drag_mode_t::marquee)
        {
            context.outline(render_rectangle_t{(full.left + MARGIN) + (min(drag_start.x, drag_current.x) * zoom), (full.top + MARGIN) + (min(drag_start.y, drag_current.y) * zoom), abs(drag_current.x - drag_start.x) * zoom, abs(drag_current.y - drag_start.y) * zoom}, SELECTION_COLOR, 1.0);
        }
    }
    catch(...)
    {
        context.pop_clip();
        throw;
    }

    context.pop_clip();
}