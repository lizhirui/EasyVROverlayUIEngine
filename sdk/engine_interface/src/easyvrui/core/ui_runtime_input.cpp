#include "ui_runtime.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/common/require.h"
#include "ui_runtime_state.h"
#include "internal/control_access.h"
#include "control/menubar.h"
#include "control/menuitem.h"
#include "easyvrui/serialization/protocol_key.h"
#include "common/keyboard_key.h"
#include "control/button.h"
#include "control/toolbar.h"
#include "control/toolbar_button.h"
#include "control/item_control.h"
#include "control/listbox.h"
#include "control/listview.h"
#include "control/treeview.h"
#include "control/grid.h"
#include "control/selection_control.h"
#include "control/numericupdown.h"
#include "control/scrollpanel.h"
#include "control/tabcontrol.h"
#include "control/window.h"
#include "control/text_editor.h"
#include "control/textbox.h"
#include "control/combobox.h"
#include "control/datetime_selector.h"
#include "control/file_address_bar.h"
#include "render/render_style.h"
#include "render/render_context.h"
#include "serialization/property_encode.h"
#include "common/text_encoding.h"
#include "control/screen.h"
#include <json.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    optional<vec3_t> ui_runtime::intersect_plane(const pose_t &plane, vec3_t origin, vec3_t direction)
    {
        auto inverse = plane.get_inverse();
        auto local = inverse.transform_point(origin);
        auto ray = inverse.rotation.rotate(direction);

        if(abs(ray.z) <= numeric_limits<double>::epsilon())
        {
            return nullopt;
        }

        double t = -local.z / ray.z;

        if(t < 0.0)
        {
            return nullopt;
        }

        return vec3_t{t, local.x + (ray.x * t), local.y + (ray.y * t)};
    }

    rectangle_t ui_runtime::get_popup_rectangle(const item_control &item) const
    {
        auto rectangle = get_absolute_rect(item);
        auto w = get_owning_window(item);
        uint64_t left = rectangle.left;
        uint64_t top = rectangle.top;
        uint64_t width = rectangle.width;
        uint64_t height = rectangle.height;
        uint64_t row = item.get_row_height();

        if(!w || item.get_item_list().is_empty())
        {
            return {left, get_coordinate_sum(top, height), width, 0u};
        }

        if(auto combo = dynamic_cast<const combobox *>(&item))
        {
            uint64_t requested = combo->get_dropdown_width();
            width = (requested == 0u) ? width : requested;
        }

        auto client = w->get_client_rectangle();
        uint64_t frame = static_cast<uint64_t>(client.left);
        uint64_t content_right = frame + w->get_rect().width;
        width = min(width, w->get_rect().width);
        left = clamp(left, frame, content_right - width);
        uint64_t bottom = static_cast<uint64_t>(client.top) + w->get_rect().height;
        uint64_t content_bottom = (bottom > render_style::POPUP_BOTTOM_MARGIN) ? (bottom - render_style::POPUP_BOTTOM_MARGIN) : uint64_t{0u};
        uint64_t item_bottom = get_coordinate_sum(top, height);
        uint64_t below = (content_bottom > item_bottom) ? (content_bottom - item_bottom) : uint64_t{0u};
        uint64_t content_top = static_cast<uint64_t>(client.top);
        uint64_t above = (top > content_top) ? (top - content_top) : uint64_t{0u};
        uint64_t wanted = min(render_style::POPUP_MAXIMUM_VISIBLE_ITEM_COUNT, static_cast<uint64_t>(item.get_item_list().get_size()));
        bool use_below = (wanted <= (below / row)) || (below >= above);
        uint64_t extent = min(wanted, (use_below ? below : above) / row) * row;
        return {left, use_below ? item_bottom : (top - extent), width, extent};
    }

    uint64_t ui_runtime::get_visible_row_count(const item_control &item) const
    {
        uint64_t height = (dynamic_cast<const combobox *>(&item) != nullptr) ? get_popup_rectangle(item).height : item.get_rect().height;
        return max(MINIMUM_VISIBLE_ROW_COUNT, height / item.get_row_height());
    }

    int64_t ui_runtime::get_item_at(const item_control &item, double x, double y) const
    {
        rectangle_t rectangle;

        if(dynamic_cast<const listbox *>(&item) != nullptr)
        {
            rectangle = get_absolute_rect(item);
        }
        else if(auto combo = dynamic_cast<const combobox *>(&item); combo && is_expanded(*combo))
        {
            rectangle = get_popup_rectangle(item);
        }
        else
        {
            return NO_ITEM_INDEX;
        }

        double top = static_cast<double>(rectangle.top);
        double origin_left = static_cast<double>(rectangle.left);

        if(dynamic_cast<const listbox *>(&item) != nullptr)
        {
            auto ancestor = dynamic_cast<const control *>(item.get_parent());

            while(ancestor != nullptr)
            {
                if(dynamic_cast<const scrollpanel *>(ancestor) != nullptr)
                {
                    auto content = scrollpanel::get_unclipped_rectangle(item);
                    top = content.top;
                    origin_left = content.left;
                    break;
                }

                ancestor = dynamic_cast<const control *>(ancestor->get_parent());
            }
        }

        if(!is_point_in_rectangle(rectangle, x, y))
        {
            return NO_ITEM_INDEX;
        }

        if(auto list = dynamic_cast<const listbox *>(&item); list && list->is_scrollbar_at(x - origin_left, y - top))
        {
            return NO_ITEM_INDEX;
        }

        uint64_t count = static_cast<uint64_t>(item.get_item_list().get_size());
        uint64_t offset = item.get_scroll_offset();

        if(offset >= count)
        {
            return NO_ITEM_INDEX;
        }

        double row = (y - top) / static_cast<double>(item.get_row_height());

        if(row >= static_cast<double>(count - offset))
        {
            return NO_ITEM_INDEX;
        }

        uint64_t index = offset + static_cast<uint64_t>(row);
        return (index <= static_cast<uint64_t>(numeric_limits<int64_t>::max())) ? static_cast<int64_t>(index) : NO_ITEM_INDEX;
    }

    rectangle_t ui_runtime::get_datetime_popup_rectangle(const datetime_selector &item) const
    {
        auto owner = get_owning_window(item);

        if(!owner)
        {
            return {0u, 0u, 0u, 0u};
        }

        auto anchor = get_absolute_rect(item);
        auto client = owner->get_client_rectangle();
        uint64_t client_left = static_cast<uint64_t>(client.left);
        uint64_t client_top = static_cast<uint64_t>(client.top);
        uint64_t client_bottom = client_top + static_cast<uint64_t>(client.height);
        uint64_t width = min(datetime_selector::POPUP_WIDTH, static_cast<uint64_t>(client.width));
        uint64_t anchor_top = clamp(anchor.top, client_top, client_bottom);
        uint64_t anchor_bottom = anchor_top + min(anchor.height, client_bottom - anchor_top);
        uint64_t above = anchor_top - client_top;
        uint64_t below = client_bottom - anchor_bottom;
        bool open_below = (below >= datetime_selector::POPUP_HEIGHT) || (below >= above);
        uint64_t height = min(datetime_selector::POPUP_HEIGHT, open_below ? below : above);
        uint64_t left = clamp(anchor.left, client_left, client_left + (static_cast<uint64_t>(client.width) - width));
        return {left, open_below ? anchor_bottom : (anchor_top - height), width, height};
    }

    ray_hit_t ui_runtime::get_target_at(const window &item, double left, double top) const
    {
        ray_hit_t result{get_id(item), 0u, 0.0, left, top, interaction_target_t::surface, !is_interactable(item)};
        auto size = item.get_surface_rectangle();

        if((((left < 0.0) || (left >= static_cast<double>(size.width))) || (top < 0.0)) || (top >= static_cast<double>(size.height)))
        {
            return result;
        }

        result.rotation_handle = item.get_rotation_handle_at(left, top);

        if(result.rotation_handle && item.get_resizable())
        {
            result.target = interaction_target_t::resize;
            return result;
        }

        auto body = item.get_body_rectangle();
        double right = body.left + body.width;
        double bottom = body.top + body.height;

        if(((left < body.left) || (left >= right)) || ((top < body.top) || (top >= bottom)))
        {
            return result;
        }

        if(auto bar = item.get_menu(); (bar && bar->get_visible()) && bar->contains_point(left, top))
        {
            auto entry = bar->get_item_at(left, top);
            result.control = entry ? entry->get_id() : bar->get_id();
            result.target = interaction_target_t::control;
            result.blocked = (result.blocked || !bar->get_enabled()) || (entry && (!is_interactable(*entry) || entry->get_separator()));
            return result;
        }

        if(auto mode = item.get_tracking_mode_at(left, top))
        {
            result.target = interaction_target_t::tracking_option;
            result.tracking_mode = mode;
            result.blocked = result.blocked || !item.get_is_tracking_available(*mode);
            return result;
        }

        if(top < item.get_title_bottom())
        {
            auto close = item.get_close_button_rectangle();

            if((item.get_show_close_button() && (left >= close.left)) && (left < (close.left + close.width)))
            {
                result.target = interaction_target_t::close_button;
            }
            else if(auto button = item.get_tracking_button_rectangle(); !item.get_tracking_mode_set().empty() && ((left >= button.left) && (left < (button.left + button.width))))
            {
                result.target = interaction_target_t::tracking_button;
            }
            else if(item.get_movable())
            {
                result.target = interaction_target_t::move;
            }

            return result;
        }

        if(item.is_corner_handle_at(true, left, top))
        {
            result.target = interaction_target_t::scale;
            return result;
        }

        if(item.is_corner_handle_at(false, left, top))
        {
            result.target = interaction_target_t::curvature_adjust;
            return result;
        }

        auto child_list = get_descendant_list(item);

        for(auto it = child_list.rbegin();it != child_list.rend();it++)
        {
            if(auto selector = dynamic_cast<datetime_selector *>(*it); (selector && selector->popup_open) && (is_interactable(*selector) && is_point_in_rectangle(get_datetime_popup_rectangle(*selector), left, top)))
            {
                result.control = get_id(*selector);
                result.target = interaction_target_t::control;
                return result;
            }

            auto combo = dynamic_cast<combobox *>(*it);

            if(((combo && is_expanded(*combo)) && combo->get_visible()) && (get_item_at(*combo, left, top) > NO_ITEM_INDEX))
            {
                result.control = get_id(*combo);
                result.target = interaction_target_t::control;
                result.blocked = result.blocked || !is_interactable(*combo);
                return result;
            }
        }

        for(auto it = child_list.rbegin();it != child_list.rend();it++)
        {
            auto c = *it;

            if(dynamic_cast<toolbar *>(c) != nullptr)
            {
                continue;
            }

            if(auto toolbar_entry = dynamic_cast<toolbar_button *>(c); toolbar_entry && toolbar_entry->get_separator())
            {
                continue;
            }

            if(c->get_visible() && !dynamic_cast<menu_container *>(c))
            {
                bool contained = true;
                auto ancestor = dynamic_cast<control *>(c->get_parent());

                while((ancestor != nullptr) && (ancestor != &item))
                {
                    auto clip = get_absolute_rect(*ancestor);
                    contained = contained && is_point_in_rectangle(clip, left, top);

                    if(auto panel = dynamic_cast<scrollpanel *>(ancestor))
                    {
                        auto viewport = panel->get_viewport_rectangle(scrollpanel::get_unclipped_rectangle(*panel));
                        contained = contained && (((left >= viewport.left) && (left < (viewport.left + viewport.width))) && ((top >= viewport.top) && (top < (viewport.top + viewport.height))));
                    }

                    ancestor = dynamic_cast<control *>(ancestor->get_parent());
                }

                if(!contained)
                {
                    continue;
                }

                auto rectangle = get_absolute_rect(*c);

                if(is_point_in_rectangle(rectangle, left, top))
                {
                    result.control = get_id(*c);
                    result.target = interaction_target_t::control;
                    result.blocked = result.blocked || !is_interactable(*c);
                    return result;
                }
            }
        }

        return result;
    }

    void ui_runtime::clear_hover(const u32string &hand)
    {
        auto &p = pointer_map.at(hand);
        auto old = p.hover;
        p.hover.reset();
        uint64_t entered = exchange(p.entered_control, uint64_t{0u});

        if(!old)
        {
            return;
        }

        if(auto w = get_window_by_id(old->window))
        {
            get_record(*w).revision++;

            if(auto c = get_widget(entered))
            {
                emit_event(*c, control_input_type_t::pointer_leave, c->on_pointer_leave, {{"pointer", convert_u32str_to_str(hand)}});
            }
        }
    }

    void ui_runtime::activate(uint64_t id)
    {
        if(id)
        {
            auto w = get_window_by_id(id);
            REQUIRE(w && is_interactable(*w), error_key_t::window_activation_failed);
        }

        if(id == active)
        {
            return;
        }

        set_menu_alt_window(0u);
        auto old = get_window_by_id(active);
        active = id;
        state->activation_revision++;
        uint64_t revision = state->activation_revision;

        if(old)
        {
            if(auto bar = old->get_menu())
            {
                bar->close(false);
            }

            emit_event(*old, control_input_type_t::none, old->on_deactivated);
        }

        if(auto current = get_window_by_id(id); ((current && (active == id)) && (state->activation_revision == revision)) && is_interactable(*current))
        {
            erase(window_list, id);
            window_list.push_back(id);
            emit_event(*current, control_input_type_t::none, current->on_activated);
        }
    }

    bool ui_runtime::is_focused(const control &item) const
    {
        uint64_t id = get_id(item);

        if(focus != id)
        {
            return false;
        }

        auto owner = get_owning_window(item);
        bool owns_input = owner && (get_id(*owner) == state->route_window);

        if((pending_focus && ((*pending_focus) != id)) && (state->pending_focus_select_global || owns_input))
        {
            return false;
        }

        if(owner)
        {
            auto pending = state->pending_window_focus_map.find(get_id(*owner));

            if((pending != state->pending_window_focus_map.end()) && (pending->second != id))
            {
                return false;
            }
        }

        return true;
    }

    void ui_runtime::refresh_focus_visual()
    {
        if(auto current = get_widget(focus))
        {
            notify_changed(*current);
        }
    }

    void ui_runtime::set_focus(uint64_t id)
    {
        auto c = get_widget(id);

        if(id)
        {
            REQUIRE((c && is_interactable(*c)) && c->is_focusable(), error_key_t::control_focus_failed);
        }

        auto selected = get_widget(focus);
        auto target_owner = c ? get_owning_window(*c) : (selected ? get_owning_window(*selected) : nullptr);
        bool changes_input_path = target_owner && (get_id(*target_owner) == state->route_window);

        if(focus == id)
        {
            if(pending_focus)
            {
                state->pending_focus_select_global = changes_input_path;

                if(changes_input_path)
                {
                    pending_focus = id;
                    refresh_focus_visual();
                }
            }

            if(changes_input_path && !pending_focus)
            {
                input_ui_requested = can_open_input_ui(c.get());
                sync_input_ui();
            }

            return;
        }

        state->menu_alt_candidate = false;

        if((!component_session && changes_input_path) && ((input_ui_open || input_show_pending) || input_hide_pending))
        {
            pending_focus = id;
            state->pending_focus_select_global = true;
            refresh_focus_visual();

            if(!focus_barrier)
            {
                focus_barrier = true;

                request_input_hide([this, window = get_id(*target_owner)](const json &response)
                {
                    focus_barrier = false;
                    auto target = pending_focus;
                    bool select_global = state->pending_focus_select_global;
                    pending_focus.reset();
                    state->pending_focus_select_global = false;
                    refresh_focus_visual();

                    if(response.value("ok", false) && target)
                    {
                        auto current = get_widget(*target);
                        auto owner = current ? get_owning_window(*current) : nullptr;
                        uint64_t id = (((owner && (get_id(*owner) == window)) && is_interactable(*current)) && current->is_focusable()) ? (*target) : uint64_t{};

                        if(select_global && (focus != id))
                        {
                            set_focus(id);
                        }
                        else
                        {
                            set_window_focus(window, id);
                        }
                    }
                });
            }

            return;
        }

        if(pending_focus)
        {
            state->pending_focus_select_global = false;
        }

        apply_focus(id);
    }

    uint64_t ui_runtime::get_input_focus() const
    {
        if(state->dispatch_window != 0u)
        {
            auto found = state->window_focus_map.find(state->dispatch_window);
            return (found == state->window_focus_map.end()) ? uint64_t{} : found->second;
        }

        return focus;
    }

    uint64_t ui_runtime::get_input_window() const
    {
        return (state->dispatch_window == 0u) ? active : state->dispatch_window;
    }

    void ui_runtime::apply_window_focus(uint64_t window, uint64_t id, bool select_global)
    {
        auto current = get_widget(id);
        auto old = get_widget(state->window_focus_map[window]);
        state->window_focus_map[window] = id;
        state->window_focus_revision_map[window]++;
        uint64_t revision = state->window_focus_revision_map[window];

        if(select_global)
        {
            auto previous = get_widget(focus);
            focus = id;

            if((previous && (previous != current)) && (previous != old))
            {
                notify_changed(*previous);
            }

            if((current && (old == current)) && (previous != current))
            {
                notify_changed(*current);
            }
        }

        if((state->route_window == window) || ((state->route_window == 0u) && select_global))
        {
            input_ui_requested = can_open_input_ui(current.get());
        }

        if(old && (old != current))
        {
            if(auto view = dynamic_cast<screen *>(old.get()))
            {
                view->release_keyboard();
            }

            notify_changed(*old);
            emit_event(*old, control_input_type_t::focus_out, old->on_focus_out);
        }

        auto selected = state->window_focus_map.find(window);
        auto updated = state->window_focus_revision_map.find(window);
        bool same_focus = (selected != state->window_focus_map.end()) && (selected->second == id);
        bool same_revision = (updated != state->window_focus_revision_map.end()) && (updated->second == revision);

        if(((current && (old != current)) && (same_focus && same_revision)) && is_interactable(*current))
        {
            notify_changed(*current);
            emit_event(*current, control_input_type_t::focus_in, current->on_focus_in);
        }

        sync_input_ui();
    }

    void ui_runtime::apply_focus(uint64_t id)
    {
        auto current = get_widget(id);
        auto old = get_widget(focus);
        auto owner = current ? get_owning_window(*current) : (old ? get_owning_window(*old) : nullptr);

        if(owner)
        {
            apply_window_focus(get_id(*owner), id, true);
        }
        else
        {
            focus = id;
        }
    }

    void ui_runtime::set_window_focus(uint64_t window, uint64_t id)
    {
        auto current = get_widget(id);

        if(id != 0u)
        {
            auto owner = current ? get_owning_window(*current) : nullptr;
            REQUIRE(((owner && (get_id(*owner) == window)) && is_interactable(*current)) && current->is_focusable(), error_key_t::control_focus_failed);
        }

        if(focus_barrier && (state->route_window == window))
        {
            pending_focus = id;
            refresh_focus_visual();
            return;
        }

        if(state->window_focus_map[window] == id)
        {
            if(state->pending_window_focus_map.contains(window))
            {
                state->pending_window_focus_map[window] = id;
                refresh_focus_visual();
            }
            else if((state->route_window == window) && !input_hide_pending)
            {
                input_ui_requested = can_open_input_ui(current.get());
                sync_input_ui();
            }

            return;
        }

        if((!component_session && (state->route_window == window)) && ((input_ui_open || input_show_pending) || input_hide_pending))
        {
            state->pending_window_focus_map[window] = id;
            refresh_focus_visual();

            if(state->window_focus_barrier_set.insert(window).second)
            {
                request_input_hide([this, window](const json &response)
                {
                    state->window_focus_barrier_set.erase(window);
                    auto found = state->pending_window_focus_map.find(window);

                    if(found == state->pending_window_focus_map.end())
                    {
                        return;
                    }

                    uint64_t target = found->second;
                    state->pending_window_focus_map.erase(found);
                    refresh_focus_visual();

                    if(response.value("ok", false))
                    {
                        auto current = get_widget(target);
                        auto owner = current ? get_owning_window(*current) : nullptr;
                        set_window_focus(window, (((owner && (get_id(*owner) == window)) && is_interactable(*current)) && current->is_focusable()) ? target : uint64_t{});
                    }
                });
            }

            return;
        }

        auto selected = get_widget(focus);
        auto owner = selected ? get_owning_window(*selected) : nullptr;
        apply_window_focus(window, id, !owner || (get_id(*owner) == window));
    }

    uint64_t ui_runtime::get_text_index(const control &item, double x, double y) const
    {
        return get_text_hit(item, x, y).first;
    }

    pair<uint64_t, bool> ui_runtime::get_text_hit(const control &item, double x, double y) const
    {
        auto editor = item.get_editor();

        if(editor == nullptr)
        {
            return {};
        }

        auto rectangle = get_absolute_rect(item);
        double origin_left = static_cast<double>(rectangle.left);
        double origin_top = static_cast<double>(rectangle.top);
        auto ancestor = dynamic_cast<const control *>(item.get_parent());

        while(ancestor != nullptr)
        {
            if(dynamic_cast<const scrollpanel *>(ancestor) != nullptr)
            {
                auto content = scrollpanel::get_unclipped_rectangle(item);
                origin_left = content.left;
                origin_top = content.top;
                break;
            }

            ancestor = dynamic_cast<const control *>(ancestor->get_parent());
        }

        return editor->get_text_hit(x - origin_left, y - origin_top);
    }

    void ui_runtime::activate_control(uint64_t id, const u32string &pointer, double left, double top)
    {
        auto c = get_widget(id);

        if(!c || !is_interactable(*c))
        {
            return;
        }

        if(dynamic_pointer_cast<toolbar>(c) != nullptr)
        {
            return;
        }

        if(auto toolbar_entry = dynamic_pointer_cast<toolbar_button>(c); toolbar_entry && toolbar_entry->get_separator())
        {
            return;
        }

        if(auto entry = dynamic_pointer_cast<menuitem>(c))
        {
            if(auto bar = entry->get_menubar())
            {
                bar->invoke_item(*entry);
            }

            return;
        }

        auto page_control = dynamic_pointer_cast<tabcontrol>(c);
        auto selected_index = page_control ? control_access::get_selection_index_at(*page_control, left, top, get_absolute_rect(*page_control)) : optional<int64_t>{};

        if(selected_index)
        {
            page_control->set_selected_index(*selected_index);
        }
        else if(auto selector = dynamic_pointer_cast<datetime_selector>(c))
        {
            selector->select_at(left, top);
        }
        else if(auto combo = dynamic_pointer_cast<combobox>(c))
        {
            int64_t index = get_item_at(*combo, left, top);

            if(index > NO_ITEM_INDEX)
            {
                combo->accept_dropdown_item(index);
            }
            else
            {
                auto rectangle = scrollpanel::get_unclipped_rectangle(*combo);
                double field_right = rectangle.left + max(0.0, rectangle.width - render_style::COMBOBOX_BUTTON_WIDTH);
                bool text_area = ((combo->get_editor() != nullptr) && (left < field_right)) && is_point_in_rectangle(get_absolute_rect(*combo), left, top);

                if(!text_area)
                {
                    combo->set_dropped_down(!is_expanded(*combo));
                }
            }
        }
        else if(auto list = dynamic_pointer_cast<listbox>(c))
        {
            int64_t index = get_item_at(*list, left, top);

            if(index > NO_ITEM_INDEX)
            {
                list->set_selected_index(index);
            }
        }

        emit_event(*c, control_input_type_t::click, c->on_click, {{"pointer", convert_u32str_to_str(pointer)}, {"left", left}, {"top", top}});
    }

    bool ui_runtime::is_window_gesture(interaction_target_t target)
    {
        return ((target == interaction_target_t::move) || (target == interaction_target_t::rotate)) || (((target == interaction_target_t::resize) || (target == interaction_target_t::scale)) || (target == interaction_target_t::curvature_adjust));
    }

    void ui_runtime::release(const u32string &hand, bool cancelled)
    {
        auto &p = pointer_map.at(hand);
        auto capture = p.capture;
        p.capture.reset();

        if(capture && is_window_gesture(capture->target))
        {
            p.release_required = p.release_required || p.down;
            p.grip_release_required = p.grip_release_required || (cancelled && p.grip_down);
        }

        if(capture)
        {
            send_request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::pointer_release)}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}});
        }

        if(!capture)
        {
            return;
        }

        auto w = get_window_by_id(capture->window);

        if(!w)
        {
            return;
        }

        get_record(*w).revision++;

        if(capture->target == interaction_target_t::rotate)
        {
            notify_changed(*w);
            finish_window_rotation(*w, hand, cancelled);
            return;
        }

        if(capture->target == interaction_target_t::curvature_adjust)
        {
            auto now = chrono::steady_clock::now();

            if((!cancelled && !capture->curvature_changed) && ((now - capture->pressed_at) <= CURVATURE_DOUBLE_CLICK_INTERVAL))
            {
                p.last_curvature_window = capture->window;
                p.last_curvature_release = now;
            }
            else
            {
                p.last_curvature_window = 0u;
            }

            emit_event(*w, control_input_type_t::none, w->on_curvature_adjust_end, {{"pointer", convert_u32str_to_str(hand)}, {"cancelled", cancelled}, {"captured", true}});
            return;
        }

        if(is_window_gesture(capture->target))
        {
            auto &handler_list = (capture->target == interaction_target_t::move) ? w->on_move_end : ((capture->target == interaction_target_t::resize) ? w->on_resize_end : w->on_scale_end);
            emit_event(*w, control_input_type_t::none, handler_list, {{"pointer", convert_u32str_to_str(hand)}, {"cancelled", cancelled}, {"captured", true}});
            return;
        }

        bool same = ((((!cancelled && p.hover) && (p.hover->window == get_id(*w))) && (p.hover->control == capture->control)) && (p.hover->target == capture->target)) && (!p.hover->blocked && (p.hover->tracking_mode == capture->tracking_mode));

        if(capture->target == interaction_target_t::tracking_button)
        {
            if(((same && is_interactable(*w)) && w->get_show_title_bar()) && !w->get_tracking_mode_set().empty())
            {
                w->tracking_popup_open = !w->tracking_popup_open;
                notify_changed(*w);
            }

            return;
        }

        if(capture->target == interaction_target_t::tracking_option)
        {
            if((((same && w->tracking_popup_open) && capture->tracking_mode) && w->get_tracking_mode_set().contains(*capture->tracking_mode)) && w->get_is_tracking_available(*capture->tracking_mode))
            {
                auto mode = *capture->tracking_mode;
                w->close_tracking_popup();
                w->reparent(mode, true);
            }

            return;
        }

        if(capture->target == interaction_target_t::close_button)
        {
            if(same && is_interactable(*w))
            {
                close(w, dialog_result_t::cancel, U"close_button", false);
            }

            return;
        }

        auto target = (capture->target == interaction_target_t::surface) ? static_pointer_cast<control>(w) : get_widget(capture->control);

        if(target)
        {
            if(capture->scrollbar_drag)
            {
                end_scrollbar_drag(*target);
            }

            double left = p.hover ? p.hover->left : 0.0;
            double top = p.hover ? p.hover->top : 0.0;
            bool handled = emit_event(*target, control_input_type_t::pointer_up, target->on_pointer_up, {{"pointer", convert_u32str_to_str(hand)}, {"cancelled", cancelled}, {"captured", true}});

            if(((same && !handled) && (!capture->scrollbar_drag && (capture->control != 0u))) && is_interactable(*target))
            {
                activate_control(get_id(*target), hand, left, top);
            }
        }
    }

    void ui_runtime::change_transform(window &item, const pose_t &local, const u32string &)
    {
        item.set_transform(local);
    }

    void ui_runtime::cancel_control(uint64_t id)
    {
        cancel_control(id, 0u);
    }

    void ui_runtime::cancel_control(uint64_t id, uint64_t former_window)
    {
        if(auto selector = dynamic_pointer_cast<datetime_selector>(get_widget(id)))
        {
            selector->set_popup_open(false);
        }

        if(auto view = dynamic_pointer_cast<screen>(get_widget(id)))
        {
            view->release_keyboard();

            if(former_window != 0u)
            {
                view->release_pointer(former_window);
            }
        }

        auto former_focus = state->window_focus_map.find(former_window);

        if((former_focus != state->window_focus_map.end()) && (former_focus->second == id))
        {
            set_window_focus(former_window, 0u);
        }
        else if(focus == id)
        {
            set_focus(0);
        }
        else if(auto item = get_widget(id))
        {
            if(auto owner = get_owning_window(*item))
            {
                auto selected = state->window_focus_map.find(get_id(*owner));

                if((selected != state->window_focus_map.end()) && (selected->second == id))
                {
                    set_window_focus(selected->first, 0u);
                }
            }
        }

        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            auto &p = pointer_map.at(hand);

            if(p.capture && (p.capture->control == id))
            {
                release(hand, true);
            }

            if(p.hover && (p.hover->control == id))
            {
                clear_hover(hand);
            }
        }
    }

    void ui_runtime::change_text_selection(control &item, uint64_t anchor, uint64_t active_position, bool at_wrapped_end)
    {
        if(auto editor = item.get_editor())
        {
            editor->apply_selection(anchor, active_position, at_wrapped_end);
        }
    }

    void ui_runtime::cancel_window_gesture(window &item, interaction_target_t target)
    {
        auto id = get_id(item);

        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            auto &pointer = pointer_map.at(hand);

            if((pointer.capture && (pointer.capture->window == id)) && (pointer.capture->target == target))
            {
                release(hand, true);
            }

            if((pointer.hover && (pointer.hover->window == id)) && ((pointer.hover->target == target) || ((target == interaction_target_t::rotate) && pointer.hover->rotation_handle)))
            {
                clear_hover(hand);
            }
        }
    }

    void ui_runtime::cancel_title_interaction(window &item)
    {
        item.close_tracking_popup();

        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            auto &pointer = pointer_map.at(hand);

            if(pointer.capture && (pointer.capture->window == get_id(item)))
            {
                auto target = pointer.capture->target;

                if(((target == interaction_target_t::rotate) || (((target == interaction_target_t::move) || (target == interaction_target_t::close_button)) || (target == interaction_target_t::tracking_button))) || (target == interaction_target_t::tracking_option))
                {
                    release(hand, true);
                }
            }

            if(pointer.hover && (pointer.hover->window == get_id(item)))
            {
                if(pointer.hover->rotation_handle)
                {
                    clear_hover(hand);
                    continue;
                }

                auto target = pointer.hover->target;

                if(((target == interaction_target_t::rotate) || (((target == interaction_target_t::move) || (target == interaction_target_t::close_button)) || (target == interaction_target_t::tracking_button))) || (target == interaction_target_t::tracking_option))
                {
                    clear_hover(hand);
                }
            }
        }
    }

    void ui_runtime::cancel_window(uint64_t id, bool preserve_focus)
    {
        auto selector = state->input_selector.surface;
        auto item = get_window_by_id(id);

        if(((selector && item) && (state->input_selector.owner == id)) && (((selector->dialog && item->get_visible()) && item->get_enabled()) && (get_blocking_dialog(*item) == selector)))
        {
            preserve_focus = true;
        }

        if(auto menu_owner = get_window_by_id(id); menu_owner && menu_owner->get_menu())
        {
            menu_owner->get_menu()->close(false);
        }

        if((state->input_bar.owner == id) && !preserve_focus)
        {
            release_input_bar();
        }

        if((input_window == id) && !preserve_focus)
        {
            input_ui_requested = false;
            sync_input_bar();

            if(input_ui_open && !input_hide_pending)
            {
                hide_input_ui();
            }

            input_control = 0u;
            input_window = 0u;
            state->input_rectangle = nullptr;
        }

        if(auto c = get_widget(focus); c && !preserve_focus)
        {
            auto owner = get_owning_window(*c);

            if(owner && (get_id(*owner) == id))
            {
                if(auto view = dynamic_cast<screen *>(c.get()))
                {
                    view->release_keyboard();
                }

                set_focus(0);
            }
        }

        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            auto &p = pointer_map.at(hand);

            if(p.capture && (p.capture->window == id))
            {
                release(hand, true);
            }

            if(p.hover && (p.hover->window == id))
            {
                clear_hover(hand);
            }
        }

        if(auto w = get_window_by_id(id))
        {
            w->close_tracking_popup();

            for(auto child : get_descendant_list(*w))
            {
                if(auto date_input = dynamic_cast<datetime_selector *>(child))
                {
                    date_input->set_popup_open(false);
                }

                if(auto combo = dynamic_cast<combobox *>(child); combo && is_expanded(*combo))
                {
                    combo->expanded = false;
                    notify_changed(*combo);
                }
            }
        }

        if((active == id) && !preserve_focus)
        {
            activate(0);
        }
    }

    void ui_runtime::handle_pointer_lost(const u32string &hand)
    {
        auto hovered = pointer_map.at(hand).hover;

        if(auto item = hovered ? get_window_by_id(hovered->window) : nullptr)
        {
            item->close_tracking_popup();
        }

        release(hand, true);
        clear_hover(hand);
        auto &p = pointer_map.at(hand);
        p.down = false;
        p.release_required = true;
        p.grip_down = false;
        p.grip_release_required = true;
        state->controller_input_map.erase(hand);
        state->pointer_scroll_map.erase(hand);
    }

    void ui_runtime::update_pointer(const u32string &hand, vec3_t origin, vec3_t direction, bool down, quat_t rotation, const optional<ray_hit_t> &hit, bool grip_down)
    {
        auto &p = pointer_map.at(hand);
        bool was_down = p.down;
        bool was_grip_down = p.grip_down;

        if((down != was_down) || (grip_down != was_grip_down))
        {
            state->menu_alt_candidate = false;
        }

        p.down = down;
        p.grip_down = grip_down;

        if(grip_down || was_grip_down)
        {
            p.release_required = p.release_required || down;
            was_down = true;
        }

        if(p.release_required)
        {
            if(!down)
            {
                p.release_required = false;
            }

            was_down = true;
        }

        if(p.grip_release_required)
        {
            if(!grip_down)
            {
                p.grip_release_required = false;
            }

            was_grip_down = true;
        }

        p.origin = origin;
        p.direction = direction.get_normalized();
        p.rotation = rotation.get_normalized();
        auto previous = p.hover;
        bool changed_target = (hit.has_value() != previous.has_value()) || ((hit && previous) && ((((hit->window != previous->window) || (hit->control != previous->control)) || (hit->target != previous->target)) || ((hit->blocked != previous->blocked) || ((hit->tracking_mode != previous->tracking_mode) || (hit->rotation_handle != previous->rotation_handle)))));

        if(changed_target)
        {
            clear_hover(hand);
            p.hover = hit;

            if(hit && !hit->blocked)
            {
                auto source = get_widget(hit->control ? hit->control : hit->window);

                if(source)
                {
                    p.entered_control = get_id(*source);
                    emit_event(*source, control_input_type_t::pointer_enter, source->on_pointer_enter, {{"pointer", convert_u32str_to_str(hand)}});
                }
            }
        }
        else
        {
            p.hover = hit;
        }

        if((changed_target && hit) && !hit->blocked)
        {
            if(auto entry = dynamic_pointer_cast<menuitem>(get_widget(hit->control)))
            {
                if(auto bar = entry->get_menubar())
                {
                    bar->hover_item(*entry);
                }
            }
        }

        if(hit)
        {
            if(auto w = get_window_by_id(hit->window))
            {
                if(((changed_target || !previous) || (previous->left != hit->left)) || (previous->top != hit->top))
                {
                    get_record(*w).revision++;

                    if(!hit->blocked)
                    {
                        auto source = get_widget(p.capture ? (p.capture->control ? p.capture->control : p.capture->window) : (hit->control ? hit->control : hit->window));

                        if(source)
                        {
                            emit_event(*source, control_input_type_t::pointer_move, source->on_pointer_move, {{"pointer", convert_u32str_to_str(hand)}, {"left", hit->left}, {"top", hit->top}});
                        }
                    }
                }
            }
        }

        if((grip_down && !was_grip_down) && (p.capture && !is_window_gesture(p.capture->target)))
        {
            release(hand, true);
        }

        if(p.capture)
        {
            auto cap = *p.capture;
            auto w = get_window_by_id(cap.window);
            auto c = get_widget(cap.control);
            bool valid = (w && is_interactable(*w)) && (is_eligible(*w, hand) && (!cap.control || (c && is_interactable(*c))));

            if(valid)
            {
                valid = (((!is_window_gesture(cap.target) || get_reference(*w)) && ((cap.target != interaction_target_t::move) || w->get_movable())) && (((cap.target != interaction_target_t::rotate) || (w->get_rotatable() && (w->get_rotation_frame_thickness() > 0.0))) && ((cap.target != interaction_target_t::resize) || (w->get_resizable() && !w->get_auxiliary())))) && (((cap.target != interaction_target_t::scale) || w->get_scalable()) && ((cap.target != interaction_target_t::curvature_adjust) || w->get_curvature_adjustable()));
            }

            if(!valid)
            {
                release(hand, true);
            }
            else if((cap.target == interaction_target_t::move) || (cap.target == interaction_target_t::rotate))
            {
                if(!grip_down)
                {
                    release(hand, false);
                }
                else if(get_reference(*w))
                {
                    if(cap.target == interaction_target_t::rotate)
                    {
                        update_window_rotation(*w, hand);
                    }
                    else
                    {
                        update_window_grab(*w, hand);
                    }
                }
                else
                {
                    release(hand, true);
                }
            }
            else if(cap.target == interaction_target_t::resize)
            {
                if(!down)
                {
                    release(hand, false);
                }
                else if(auto reference = get_reference(*w))
                {
                    update_window_size(*w, cap, *reference, origin + (p.direction * cap.distance));
                }
            }
            else if((cap.target == interaction_target_t::scale) || (cap.target == interaction_target_t::curvature_adjust))
            {
                if(!down)
                {
                    release(hand, false);
                }
                else
                {
                    auto delta = cap.plane.rotation.get_inverse().rotate((origin + (p.direction * cap.distance)) - cap.point);

                    if(cap.target == interaction_target_t::curvature_adjust)
                    {
                        double maximum_curvature = get_maximum_handle_curvature(w->get_physical_width());
                        double direction_sign = cap.backside ? -1.0 : 1.0;
                        double next = clamp(cap.curvature + (delta.x * (direction_sign * CURVATURE_DRAG_SENSITIVITY)), 0.0, maximum_curvature);
                        p.capture->curvature_changed = p.capture->curvature_changed || (next != w->get_curvature());
                        w->set_curvature(next);
                    }
                    else
                    {
                        double aspect = w->get_physical_height() / w->get_physical_width();
                        double width_delta = (delta.x - (aspect * delta.y)) / (1.0 + (aspect * aspect));
                        set_window_physical_width(*w, cap.physical_width + width_delta);
                    }
                }
            }
            else if(down)
            {
                auto plane = c ? get_world_pose(*w) : optional<pose_t>(cap.plane);
                auto point = plane ? intersect_plane(*plane, origin, p.direction) : nullopt;

                if(point || (hit && (hit->window == cap.window)))
                {
                    auto surface = w->get_surface_rectangle();

                    if(cap.scrollbar_drag && c)
                    {
                        double local_left = (hit && (hit->window == cap.window)) ? hit->left : (((point->y / cap.physical_width) + 0.5) * static_cast<double>(surface.width));
                        double local_top = (hit && (hit->window == cap.window)) ? hit->top : ((0.5 - (point->z / w->get_physical_height())) * static_cast<double>(surface.height));
                        update_scrollbar_drag(*c, local_left, local_top);
                    }
                    else if(auto input = c ? c->get_editor() : nullptr; input && cap.text_selection)
                    {
                        double local_left = (hit && (hit->window == cap.window)) ? hit->left : (((point->y / cap.physical_width) + 0.5) * static_cast<double>(surface.width));
                        double local_top = (hit && (hit->window == cap.window)) ? hit->top : ((0.5 - (point->z / w->get_physical_height())) * static_cast<double>(surface.height));
                        auto [position, at_wrapped_end] = get_text_hit(*c, local_left, local_top);
                        change_text_selection(*c, cap.text_anchor, position, at_wrapped_end);
                    }
                }
            }
        }

        if((down && !was_down) && !grip_down)
        {
            for(const auto &[id, object] : object_map)
            {
                if(auto selector = dynamic_pointer_cast<datetime_selector>(object); selector && (!hit || (hit->control != id)))
                {
                    selector->set_popup_open(false);
                }
            }

            if(auto owner = get_window_by_id(active); (owner && owner->get_menu()) && owner->get_menu()->get_is_open())
            {
                if((!hit || (hit->window != owner->get_id())) || (owner->get_menu()->get_item_at(hit->left, hit->top) == nullptr))
                {
                    owner->get_menu()->close();
                    p.release_required = true;
                    return;
                }
            }

            for(auto id : window_list)
            {
                if(auto item = get_window_by_id(id); item && item->tracking_popup_open)
                {
                    bool inside = hit && ((hit->window == id) && ((hit->target == interaction_target_t::tracking_button) || (hit->target == interaction_target_t::tracking_option)));

                    if(!inside)
                    {
                        item->close_tracking_popup();
                    }
                }
            }
        }

        bool start_move = grip_down && !was_grip_down;
        bool start_trigger = ((down && !was_down) && !grip_down) && !was_grip_down;

        if(((start_move || start_trigger) && !p.capture) && hit)
        {
            auto w = get_window_by_id(hit->window);

            if((!w || !is_interactable(*w)) || !is_eligible(*w, hand))
            {
                return;
            }

            bool corner_handle = (hit->target == interaction_target_t::scale) || (hit->target == interaction_target_t::curvature_adjust);
            auto frame_handle = hit->rotation_handle;
            interaction_target_t capture_target = hit->target;

            if(start_move)
            {
                if(corner_handle || (frame_handle ? !w->get_rotatable() : !w->get_movable()))
                {
                    return;
                }

                capture_target = frame_handle ? interaction_target_t::rotate : interaction_target_t::move;
            }
            else if(hit->target == interaction_target_t::move)
            {
                capture_target = interaction_target_t::surface;
            }

            if(hit->blocked && (capture_target != interaction_target_t::rotate))
            {
                return;
            }

            bool handle_target = corner_handle || (capture_target == interaction_target_t::resize);

            if(!is_internal(*w) && !w->get_auxiliary())
            {
                activate(get_id(*w));
            }

            if(((!is_interactable(*w) || (frame_handle && (w->get_rotation_handle_at(hit->left, hit->top) != frame_handle))) || (((capture_target == interaction_target_t::rotate) && !w->get_rotatable()) || ((capture_target == interaction_target_t::resize) && !w->get_resizable()))) || (((capture_target == interaction_target_t::scale) && !w->get_scalable()) || ((capture_target == interaction_target_t::curvature_adjust) && !w->get_curvature_adjustable())))
            {
                return;
            }

            if(capture_target == interaction_target_t::curvature_adjust)
            {
                auto now = chrono::steady_clock::now();

                if((p.last_curvature_window == hit->window) && ((now - p.last_curvature_release) <= CURVATURE_DOUBLE_CLICK_INTERVAL))
                {
                    p.last_curvature_window = 0u;
                    p.release_required = true;
                    w->set_curvature(0.0);
                    return;
                }
            }

            for(const auto &[id, object] : object_map)
            {
                if(auto combo = dynamic_pointer_cast<combobox>(object); (combo && is_expanded(*combo)) && (id != hit->control))
                {
                    combo->expanded = false;
                    notify_changed(*combo);
                }
            }

            bool busy = false;

            for(const auto &[other_hand, other] : pointer_map)
            {
                if(((other_hand == hand) || !other.capture) || (other.capture->window != get_id(*w)))
                {
                    continue;
                }

                if(((other.capture->target == interaction_target_t::rotate) && (capture_target == interaction_target_t::rotate)) && (other.capture->rotation_handle != frame_handle))
                {
                    continue;
                }

                bool spatial_conflict = is_window_gesture(other.capture->target) || is_window_gesture(capture_target);

                if(spatial_conflict || (other.capture->control == hit->control))
                {
                    busy = true;
                }
            }

            if(busy)
            {
                return;
            }

            if(capture_target == interaction_target_t::surface)
            {
                if(!is_internal(*w) && !w->get_auxiliary())
                {
                    set_focus(0);
                }

                if(auto plane = get_world_pose(*w); plane && (is_interactable(*w) && !p.capture))
                {
                    send_request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::pointer_capture)}, {get_common_key(common_key_t::window), get_id(*w)}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}});
                    p.capture = capture_state_t{get_id(*w), 0u, interaction_target_t::surface, *plane, pose_t{}, origin + (p.direction * hit->distance), w->get_physical_width(), hit->distance, 0u};
                    p.capture_generation++;
                    emit_event(*w, control_input_type_t::pointer_down, w->on_pointer_down, {{"pointer", convert_u32str_to_str(hand)}, {"left", hit->left}, {"top", hit->top}, {"captured", true}});
                }

                return;
            }

            auto plane = get_world_pose(*w);

            if(!plane)
            {
                return;
            }

            optional<capture_state_t::resize_state_t> resize;

            if(capture_target == interaction_target_t::resize)
            {
                auto reference = get_reference(*w);

                if(!reference || !frame_handle)
                {
                    return;
                }

                resize = capture_state_t::resize_state_t{w->get_rect(), w->get_surface_rectangle(), {w->get_position(), w->orientation}, reference->get_inverse().transform_point(origin + (p.direction * hit->distance))};
            }

            double physical_width = w->get_physical_width();
            json capture_request{{get_request_key(request_key_t::op), get_operation_key(operation_key_t::pointer_capture)}, {get_common_key(common_key_t::window), get_id(*w)}, {get_common_key(common_key_t::hand), convert_u32str_to_str(hand)}, {get_common_key(common_key_t::lock_position), start_move || handle_target}};

            if(resize)
            {
                const auto &handle_direction = window::ROTATION_HANDLE_DIRECTION_LIST[*frame_handle];

                auto get_anchor_name = [](double axis)
                {
                    return (axis < 0.0) ? "min" : ((axis > 0.0) ? "max" : "center");
                };

                capture_request[get_common_key(common_key_t::lock_anchor_x)] = get_anchor_name(handle_direction.x);
                capture_request[get_common_key(common_key_t::lock_anchor_y)] = get_anchor_name(-handle_direction.y);
            }

            send_request(move(capture_request));
            p.capture = capture_state_t{get_id(*w), start_move ? uint64_t{0u} : hit->control, capture_target, *plane, pose_t{}, origin + (p.direction * hit->distance), physical_width, hit->distance, 0u};
            p.capture_generation++;
            p.capture->tracking_mode = hit->tracking_mode;
            p.capture->rotation_handle = frame_handle;
            p.capture->resize = resize;
            p.capture->curvature = w->get_curvature();
            p.capture->pressed_at = chrono::steady_clock::now();

            if(start_move || handle_target)
            {
                double horizontal = ((hit->left / static_cast<double>(w->get_surface_rectangle().width)) - 0.5) * physical_width;
                double angle = w->get_curvature() * horizontal;
                vec3_t normal{-sin(angle), 0.0, cos(angle)};
                double facing = plane->rotation.rotate(normal).calculate_dot_product(p.direction);
                p.capture->backside = facing > 0.0;

                if(capture_target == interaction_target_t::move)
                {
                    rebase_window_grab(*w, hand);
                }
            }

            get_record(*w).revision++;

            if(capture_target == interaction_target_t::rotate)
            {
                if(!is_internal(*w) && !w->get_auxiliary())
                {
                    set_focus(0);
                }

                notify_changed(*w);
                update_window_rotation(*w, hand);
                return;
            }

            if(capture_target == interaction_target_t::curvature_adjust)
            {
                if(!is_internal(*w) && !w->get_auxiliary())
                {
                    set_focus(0);
                }

                emit_event(*w, control_input_type_t::none, w->on_curvature_adjust_start, {{"pointer", convert_u32str_to_str(hand)}});
            }
            else if(is_window_gesture(capture_target))
            {
                if(!is_internal(*w) && !w->get_auxiliary())
                {
                    set_focus(0);
                }

                auto &handler_list = (capture_target == interaction_target_t::move) ? w->on_move_start : ((capture_target == interaction_target_t::resize) ? w->on_resize_start : w->on_scale_start);
                emit_event(*w, control_input_type_t::none, handler_list, {{"pointer", convert_u32str_to_str(hand)}});
            }
            else if(auto c = get_widget(hit->control))
            {
                uint64_t capture_generation = p.capture_generation;

                auto is_current_capture = [&]()
                {
                    return is_interactable(*c) && ((p.capture && (p.capture->control == hit->control)) && (p.capture_generation == capture_generation));
                };

                if(begin_scrollbar_drag(*c, hit->left, hit->top))
                {
                    if(!is_current_capture())
                    {
                        end_scrollbar_drag(*c);
                        return;
                    }

                    p.capture->scrollbar_drag = true;
                    emit_event(*c, control_input_type_t::pointer_down, c->on_pointer_down, {{"pointer", convert_u32str_to_str(hand)}, {"left", hit->left}, {"top", hit->top}});
                    return;
                }

                auto selection = dynamic_pointer_cast<selection_control>(c);
                auto content = scrollpanel::get_unclipped_rectangle(*c);

                if(selection && selection->is_blank_at(hit->left - content.left, hit->top - content.top))
                {
                    auto finish = [this, id = get_id(*c), take_focus = !is_internal(*w) && !w->get_auxiliary()]()
                    {
                        auto current = dynamic_pointer_cast<selection_control>(get_widget(id));

                        if(!current || !is_interactable(*current))
                        {
                            return;
                        }

                        if(auto table = dynamic_pointer_cast<grid>(current); table && table->get_editing())
                        {
                            if(!table->commit_edit())
                            {
                                table->cancel_edit();
                            }
                        }

                        if(current->get_clear_selection_on_blank_click())
                        {
                            current->clear_selection();
                        }

                        if(take_focus && is_interactable(*current))
                        {
                            set_focus(id);
                        }
                    };

                    if((c->get_editor() && (focus == get_id(*c))) && ((input_ui_open || input_show_pending) || input_hide_pending))
                    {
                        request_input_hide([this, id = get_id(*c), finish = move(finish)](const json &response)
                        {
                            auto pending = state->pending_window_focus_map.find(get_input_window());
                            bool same_target = (!pending_focus || ((*pending_focus) == id)) && ((pending == state->pending_window_focus_map.end()) || (pending->second == id));

                            if((response.value(get_response_key(response_key_t::ok), false) && (focus == id)) && same_target)
                            {
                                finish();
                            }
                        });
                    }
                    else
                    {
                        finish();
                    }

                    emit_event(*c, control_input_type_t::pointer_down, c->on_pointer_down, {{"pointer", convert_u32str_to_str(hand)}, {"left", hit->left}, {"top", hit->top}});
                    return;
                }

                if(auto spinner = dynamic_pointer_cast<numericupdown>(c); spinner && spinner->is_focusable())
                {
                    spinner->set_focus_target_index(spinner->get_focus_target_at(hit->left, hit->top));
                }

                if(auto tabs = dynamic_pointer_cast<tabcontrol>(c); tabs && tabs->is_focusable())
                {
                    tabs->set_focus_target_index(tabs->get_focus_target_at(hit->left, hit->top));
                }

                if((!is_internal(*w) && !w->get_auxiliary()) && !dynamic_pointer_cast<menu_container>(c))
                {
                    set_focus(c->is_focusable() ? get_id(*c) : uint64_t{0u});
                }

                if(!is_current_capture())
                {
                    return;
                }

                auto editing_grid = dynamic_pointer_cast<grid>(c);
                bool editing_cell = !editing_grid || (editing_grid->get_edit_cell() == editing_grid->get_cell_at(hit->left - content.left, hit->top - content.top));

                if(auto input = c->get_editor(); input && editing_cell)
                {
                    double right = content.left + content.width;

                    if(input->get_trailing_width() > 0.0)
                    {
                        right -= input->get_trailing_width() + render_style::TEXT_HORIZONTAL_PADDING;
                    }

                    if((hit->left < right) && is_point_in_rectangle(get_absolute_rect(*c), hit->left, hit->top))
                    {
                        auto [position, at_wrapped_end] = get_text_hit(*c, hit->left, hit->top);

                        if(!is_current_capture())
                        {
                            return;
                        }

                        p.capture->text_anchor = position;
                        p.capture->text_selection = true;
                        change_text_selection(*c, position, position, at_wrapped_end);

                        if(is_current_capture())
                        {
                            input_ui_requested = true;
                            sync_input_ui();
                        }
                    }
                }

                if(is_current_capture())
                {
                    emit_event(*c, control_input_type_t::pointer_down, c->on_pointer_down, {{"pointer", convert_u32str_to_str(hand)}, {"left", hit->left}, {"top", hit->top}});
                }
            }
        }

        if((!down && was_down) && (p.capture && !is_window_gesture(p.capture->target)))
        {
            release(hand, false);
        }
    }

    void ui_runtime::handle_pointer_scroll(const u32string &hand, int32_t step_count)
    {
        if(step_count == 0)
        {
            return;
        }

        state->menu_alt_candidate = false;
        auto &p = pointer_map.at(hand);

        if((p.capture || !p.hover) || p.hover->blocked)
        {
            return;
        }

        auto c = get_widget(p.hover->control);
        auto view = dynamic_pointer_cast<screen>(c);

        if((!view || !view->get_accept_pointer()) || !view->get_screen_available())
        {
            if(auto target = get_pointer_scroll_target(hand, static_cast<double>(step_count)))
            {
                c = move(target);
            }
        }

        if(!c || !is_interactable(*c))
        {
            return;
        }

        if(emit_event(*c, control_input_type_t::scroll, c->on_scroll, {{"pointer", convert_u32str_to_str(hand)}, {"steps", step_count}, {"left", p.hover->left}, {"top", p.hover->top}}))
        {
            return;
        }

        if(auto field = dynamic_pointer_cast<textbox>(c); (((field && !is_disposed(*field)) && field->get_multiline()) && field->get_vertical_scrollbar_visible()) && field->get_editor())
        {
            field->get_editor()->scroll_by(0.0, static_cast<double>(step_count) * static_cast<double>(render_style::DEFAULT_ROW_HEIGHT));
            return;
        }

        auto choice_control = dynamic_pointer_cast<item_control>(c);

        if(auto menu = dynamic_pointer_cast<menu_container>(c); menu && p.hover)
        {
            if(auto bar = menu->get_menubar())
            {
                bar->scroll_item_list(p.hover->left, p.hover->top, step_count);
            }

            return;
        }

        if((is_disposed(*c) || !choice_control) || (dynamic_cast<listview *>(c.get()) || (dynamic_cast<treeview *>(c.get()) || dynamic_cast<grid *>(c.get()))))
        {
            return;
        }

        uint64_t row_count = get_visible_row_count(*choice_control);
        uint64_t count = static_cast<uint64_t>(choice_control->get_item_list().get_size());
        uint64_t maximum = (count > row_count) ? (count - row_count) : uint64_t{0u};
        uint64_t offset = min(choice_control->get_scroll_offset(), maximum);

        if(step_count >= 0)
        {
            offset = min(maximum, get_coordinate_sum(offset, static_cast<uint64_t>(step_count)));
        }
        else
        {
            uint64_t delta = static_cast<uint64_t>(-static_cast<int64_t>(step_count));
            offset = (delta >= offset) ? uint64_t{0u} : (offset - delta);
        }

        choice_control->set_scroll_offset(offset);
    }

    void ui_runtime::select(control &item, uint64_t start, uint64_t length)
    {
        if(auto editor = item.get_editor())
        {
            editor->select(start, length);
        }
    }

    void ui_runtime::replace_selection(control &item, const u32string &value)
    {
        if(auto editor = item.get_editor(); editor && !editor->get_read_only())
        {
            editor->replace_selected_text(value);
        }
    }

    void ui_runtime::input_text(const u32string &text)
    {
        auto source = get_widget(get_input_focus());

        if(auto view = dynamic_cast<screen *>(source.get()); view && view->forward_keyboard_input("ime_submit", text))
        {
            return;
        }

        auto editor = source ? source->get_editor() : nullptr;

        if(((!source || !editor) || !is_interactable(*source)) || editor->get_read_only())
        {
            return;
        }

        if(emit_event(*source, control_input_type_t::text_input, editor->on_text_input, {{get_common_key(common_key_t::text), convert_u32str_to_str(text)}}))
        {
            return;
        }

        if((!is_disposed(*source) && (get_input_focus() == get_id(*source))) && is_interactable(*source))
        {
            replace_selection(*source, text);
        }
    }

    void ui_runtime::move_tab_focus(bool reverse)
    {
        auto focused = get_widget(get_input_focus());
        auto owner = focused ? get_owning_window(*focused) : get_window_by_id(get_input_window());

        if(!owner || !is_interactable(*owner))
        {
            return;
        }

        struct tab_target_t
        {
            uint64_t id;
            size_t focus_target;
            uint64_t index;
            uint64_t top;
            uint64_t left;
        };

        vector<tab_target_t> target_list;

        for(auto item : get_descendant_list(*owner))
        {
            if(item->is_focusable() && is_interactable(*item))
            {
                auto rectangle = get_absolute_rect(*item);

                for(size_t focus_target = 0u;focus_target < item->get_focus_target_count();focus_target++)
                {
                    target_list.push_back(tab_target_t{get_id(*item), focus_target, item->get_tab_index(), rectangle.top, rectangle.left});
                }
            }
        }

        stable_sort(target_list.begin(), target_list.end(), [](const tab_target_t &left, const tab_target_t &right)
        {
            if((left.index == 0u) != (right.index == 0u))
            {
                return left.index != 0u;
            }

            if(left.index != right.index)
            {
                return left.index < right.index;
            }

            if(left.top != right.top)
            {
                return left.top < right.top;
            }

            return left.left < right.left;
        });

        if(target_list.empty())
        {
            return;
        }

        uint64_t window = get_id(*owner);
        auto pending = state->pending_window_focus_map.find(window);
        uint64_t selected = (pending == state->pending_window_focus_map.end()) ? pending_focus.value_or(get_input_focus()) : pending->second;
        auto pending_control = get_widget(selected);

        auto current = ranges::find_if(target_list, [selected, pending_control](const tab_target_t &item)
        {
            return (item.id == selected) && (pending_control && (item.focus_target == pending_control->get_focus_target_index()));
        });

        size_t index = reverse ? (target_list.size() - size_t{1u}) : size_t{0u};

        if(current != target_list.end())
        {
            size_t position = static_cast<size_t>(current - target_list.begin());
            index = reverse ? ((position == 0u) ? (target_list.size() - size_t{1u}) : (position - size_t{1u})) : (((position + size_t{1u}) < target_list.size()) ? (position + size_t{1u}) : size_t{0u});
        }

        auto selected_control = get_widget(focus);
        auto target_control = get_widget(target_list.at(index).id);
        target_control->set_focus_target_index(target_list.at(index).focus_target);

        if(((state->dispatch_window != 0u) && selected_control) && (get_owning_window(*selected_control) != owner))
        {
            set_window_focus(window, target_list.at(index).id);
        }
        else
        {
            set_focus(target_list.at(index).id);
        }
    }

    uint64_t ui_runtime::get_menu_alt_window() const
    {
        return state->menu_alt_window;
    }

    void ui_runtime::set_menu_alt_window(uint64_t id)
    {
        if(state->menu_alt_window == id)
        {
            return;
        }

        uint64_t previous = exchange(state->menu_alt_window, id);
        state->menu_alt_candidate = false;

        for(uint64_t window : {previous, id})
        {
            if(auto owner = get_window_by_id(window); owner && owner->get_menu())
            {
                owner->get_menu()->invalidate();
            }
        }
    }

    void ui_runtime::handle_key_input(const u32string &key, bool shift, bool ctrl, const u32string &text, bool alt, bool meta)
    {
        state->key_modifier = keyboard_modifier_t{ctrl, shift, alt, meta};
        auto c = get_widget(get_input_focus());

        if(auto view = dynamic_cast<screen *>(c.get()); (view && view->get_accept_keyboard()) && is_interactable(*view))
        {
            state->menu_alt_candidate = false;
            uint64_t initial_focus = get_input_focus();

            if(!emit_event(*view, control_input_type_t::key_down, view->on_key_down, {{"key", convert_u32str_to_str(key)}, {"shift", shift}, {"ctrl", ctrl}, {"alt", alt}, {"meta", meta}}) && (get_input_focus() == initial_focus))
            {
                if(key.empty())
                {
                    view->forward_keyboard_input("ime_submit", text);
                }
                else
                {
                    view->forward_keyboard_input("key_down", key, shift, ctrl, alt, meta);
                }
            }

            return;
        }

        auto key_type = parse_keyboard_key(key);
        bool alt_key = (key_type == keyboard_key_t::alt) || ((key_type == keyboard_key_t::left_alt) || (key_type == keyboard_key_t::right_alt));
        uint64_t window = get_input_window();

        if(!alt_key)
        {
            state->menu_alt_candidate = false;
        }
        else if((state->menu_alt_window == 0u) && (window != 0u))
        {
            set_menu_alt_window(window);
            state->menu_alt_candidate = (!shift && !ctrl) && !meta;
        }

        auto source = c ? c : get_widget(get_input_window());
        bool address_shortcut = (!shift && !meta) && (((ctrl && !alt) && (key == U"l")) || ((alt && !ctrl) && (key == U"d")));

        if(address_shortcut)
        {
            if(auto owner = get_window_by_id(window); owner && is_interactable(*owner))
            {
                for(auto child : get_descendant_list(*owner))
                {
                    if(auto address = dynamic_cast<file_address_bar *>(child); address && is_interactable(*address))
                    {
                        address->start_editing();
                        return;
                    }
                }
            }
        }

        bool editor_shortcut = ((c && c->get_editor()) && ((ctrl && !alt) && !meta)) && (((((key == U"a") || (key == U"c")) || (key == U"x")) || (key == U"v")) || ((key == U"z") || (key == U"y")));

        if(!alt_key && !editor_shortcut)
        {
            if(auto owner = get_window_by_id(get_input_window()); (owner && owner->get_menu()) && owner->get_menu()->handle_key(key, shift, ctrl, alt, meta))
            {
                return;
            }
        }

        auto action = [this, c, key, key_type, shift, ctrl, text, alt, meta, initial_focus = get_input_focus(), initial_window = get_input_window(), initial_focus_target = c ? c->get_focus_target_index() : size_t{0u}]()
        {
            if(((get_input_focus() != initial_focus) || (get_input_window() != initial_window)) || (c && (c->get_focus_target_index() != initial_focus_target)))
            {
                return;
            }

            if(c && (is_disposed(*c) || !is_interactable(*c)))
            {
                return;
            }

            if(key_type == keyboard_key_t::tab)
            {
                if((!ctrl && !alt) && !meta)
                {
                    move_tab_focus(shift);
                }

                return;
            }

            if(((!c || is_disposed(*c)) || (get_input_focus() != get_id(*c))) || !is_interactable(*c))
            {
                return;
            }

            auto choice_control = dynamic_pointer_cast<item_control>(c);
            auto combo = dynamic_pointer_cast<combobox>(c);
            bool item_navigation_key = ((key_type == keyboard_key_t::up) || (key_type == keyboard_key_t::down)) || ((key_type == keyboard_key_t::enter) || (key_type == keyboard_key_t::escape));
            bool popup_boundary_key = (combo && is_expanded(*combo)) && ((key_type == keyboard_key_t::home) || (key_type == keyboard_key_t::end));
            bool navigate_item_list = (choice_control != nullptr) && (item_navigation_key || popup_boundary_key);

            if(auto input = c->get_editor(); input && !navigate_item_list)
            {
                uint64_t anchor = input->get_selection_anchor();
                uint64_t caret_position = input->get_selection_active();
                uint64_t start = input->get_selection_start();
                uint64_t length = input->get_selection_length();
                uint64_t end = start + length;
                uint64_t size = static_cast<uint64_t>(input->get_text().size());

                if(((ctrl && !alt) && !meta) && (key == U"a"))
                {
                    change_text_selection(*c, 0u, size);
                }
                else if(((ctrl && !alt) && !meta) && ((key == U"c") || (key == U"x")))
                {
                    if((length > 0u) && set_clipboard)
                    {
                        u32string selected = input->get_text().substr(static_cast<size_t>(start), static_cast<size_t>(length));

                        if(set_clipboard(selected) && (key == U"x"))
                        {
                            replace_selection(*c, U"");
                        }
                    }
                }
                else if(((ctrl && !alt) && !meta) && (key == U"v"))
                {
                    auto value = get_clipboard ? get_clipboard() : optional<u32string>(text);

                    if(value)
                    {
                        replace_selection(*c, *value);
                    }
                }
                else if(((ctrl && !alt) && !meta) && ((key == U"z") || (key == U"y")))
                {
                    if((key == U"y") || shift)
                    {
                        input->redo();
                    }
                    else
                    {
                        input->undo();
                    }
                }
                else if(((input->get_multiline() && ((key_type == keyboard_key_t::up) || (key_type == keyboard_key_t::down))) && !ctrl) && (!alt && !meta))
                {
                    input->move_vertical_selection((key_type == keyboard_key_t::up) ? int32_t{-1} : int32_t{1}, shift);
                }
                else if(((input->get_multiline() && ((key_type == keyboard_key_t::home) || (key_type == keyboard_key_t::end))) && !ctrl) && (!alt && !meta))
                {
                    input->move_selection_line_boundary(key_type == keyboard_key_t::end, shift);
                }
                else if(((input->get_multiline() && (key_type == keyboard_key_t::enter)) && !ctrl) && (!alt && !meta))
                {
                    input_text(U"\n");
                }
                else if((!alt && !meta) && (((key_type == keyboard_key_t::left) || (key_type == keyboard_key_t::right)) || ((key_type == keyboard_key_t::home) || (key_type == keyboard_key_t::end))))
                {
                    uint64_t position = caret_position;

                    if(key_type == keyboard_key_t::home)
                    {
                        position = 0u;
                    }
                    else if(key_type == keyboard_key_t::end)
                    {
                        position = size;
                    }
                    else if((length > 0u) && !shift)
                    {
                        position = (key_type == keyboard_key_t::left) ? start : end;
                    }
                    else if(key_type == keyboard_key_t::left)
                    {
                        position = input->get_previous_boundary(caret_position);
                    }
                    else
                    {
                        position = input->get_next_boundary(caret_position);
                    }

                    if(shift)
                    {
                        change_text_selection(*c, anchor, position);
                    }
                    else
                    {
                        change_text_selection(*c, position, position);
                    }
                }
                else if((!alt && !meta) && ((key_type == keyboard_key_t::backspace) || (key_type == keyboard_key_t::delete_key)))
                {
                    if(input->get_read_only())
                    {
                        return;
                    }

                    if(length == 0u)
                    {
                        if((key_type == keyboard_key_t::backspace) && (start > 0u))
                        {
                            input->set_selection(input->get_previous_boundary(start), start);
                        }
                        else if((key_type == keyboard_key_t::delete_key) && (start < size))
                        {
                            input->set_selection(start, input->get_next_boundary(start));
                        }
                    }

                    replace_selection(*c, U"");
                }
                else if(((!text.empty() && !ctrl) && !alt) && !meta)
                {
                    input_text(text);
                }
            }
            else if(choice_control && !choice_control->get_item_list().is_empty())
            {
                int64_t count = static_cast<int64_t>(choice_control->get_item_list().get_size());

                if((((key_type == keyboard_key_t::up) || (key_type == keyboard_key_t::down)) || (key_type == keyboard_key_t::home)) || (key_type == keyboard_key_t::end))
                {
                    int64_t next = (key_type == keyboard_key_t::home) ? int64_t{0} : ((key_type == keyboard_key_t::end) ? (count - int64_t{1}) : clamp(choice_control->get_selected_index() + ((key_type == keyboard_key_t::up) ? int64_t{-1} : int64_t{1}), int64_t{0}, count - int64_t{1}));
                    choice_control->set_selected_index(next);
                    uint64_t row_count = get_visible_row_count(*choice_control);
                    uint64_t offset = min(choice_control->get_scroll_offset(), static_cast<uint64_t>(count - int64_t{1}));
                    uint64_t position = static_cast<uint64_t>(next);

                    if(position < offset)
                    {
                        offset = position;
                    }
                    else if((position - offset) >= row_count)
                    {
                        offset = (position - row_count) + uint64_t{1u};
                    }

                    choice_control->set_scroll_offset(offset);
                }
                else if(combo && ((key_type == keyboard_key_t::enter) || (key_type == keyboard_key_t::space)))
                {
                    combo->expanded = !is_expanded(*combo);
                    notify_changed(*combo);
                }
                else if(combo && (key_type == keyboard_key_t::escape))
                {
                    combo->expanded = false;
                    notify_changed(*combo);
                }
            }
            else if(dynamic_pointer_cast<button>(c) && ((key_type == keyboard_key_t::enter) || (key_type == keyboard_key_t::space)))
            {
                activate_control(get_id(*c), U"keyboard", 0.0, 0.0);
            }
        };

        if(source)
        {
            if(emit_event(*source, control_input_type_t::key_down, source->on_key_down, {{"key", convert_u32str_to_str(key)}, {"shift", shift}, {"ctrl", ctrl}, {"alt", alt}, {"meta", meta}}))
            {
                state->menu_alt_candidate = false;
                return;
            }
        }

        action();
    }

    void ui_runtime::handle_key_up(const u32string &key, bool shift, bool ctrl, bool alt, bool meta, bool alt_tap)
    {
        state->key_modifier = keyboard_modifier_t{ctrl, shift, alt, meta};
        uint64_t selected = get_input_focus();
        auto focused = get_widget(selected);

        if(auto view = dynamic_cast<screen *>(focused.get()); view && view->forward_keyboard_input("key_up", key))
        {
            state->menu_alt_candidate = false;
            emit_event(*view, control_input_type_t::key_up, view->on_key_up, {{"key", convert_u32str_to_str(key)}, {"shift", shift}, {"ctrl", ctrl}, {"alt", alt}, {"meta", meta}});
            return;
        }

        uint64_t window = get_input_window();
        auto key_type = parse_keyboard_key(key);
        bool alt_key = (key_type == keyboard_key_t::alt) || ((key_type == keyboard_key_t::left_alt) || (key_type == keyboard_key_t::right_alt));
        bool toggle_menu = ((alt_key && alt_tap) && (state->menu_alt_candidate && (state->menu_alt_window == window))) && ((!alt && !shift) && (!ctrl && !meta));

        if(alt_key)
        {
            state->menu_alt_candidate = false;

            if(!alt)
            {
                set_menu_alt_window(0u);
            }
        }

        auto source = get_widget(selected ? selected : window);

        if(source && emit_event(*source, control_input_type_t::key_up, source->on_key_up, {{"key", convert_u32str_to_str(key)}, {"shift", shift}, {"ctrl", ctrl}, {"alt", alt}, {"meta", meta}}))
        {
            return;
        }

        if((toggle_menu && (get_input_window() == window)) && (get_input_focus() == selected))
        {
            if(auto owner = get_window_by_id(window); owner && is_interactable(*owner))
            {
                auto bar = owner->get_menu();

                if((bar && bar->get_visible()) && bar->get_enabled())
                {
                    if(bar->get_is_open())
                    {
                        bar->close();
                    }
                    else
                    {
                        bar->open();
                    }
                }
            }
        }
    }
}