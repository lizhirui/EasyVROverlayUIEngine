#include "ui_runtime.h"
#include "easyvr/serialization/protocol_key.h"
#include "ui_runtime_state.h"
#include "control/label.h"
#include "control/combobox.h"
#include "control/listbox.h"
#include "control/button.h"
#include "control/panel.h"
#include "control/scrollpanel.h"
#include "control/window.h"
#include "render/render_context.h"
#include "serialization/property_encode.h"
#include "common/keyboard_key.h"
#include "common/text_encoding.h"
#include <json.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace easyvr
{
    using namespace std;

    uint64_t ui_runtime::get_coordinate_sum(uint64_t first, uint64_t second)
    {
        const uint64_t MAXIMUM = numeric_limits<uint64_t>::max();
        return (second > (MAXIMUM - first)) ? MAXIMUM : (first + second);
    }

    bool ui_runtime::is_point_in_rectangle(const rectangle_t &rectangle, double left, double top)
    {
        double rectangle_left = static_cast<double>(rectangle.left);
        double rectangle_top = static_cast<double>(rectangle.top);
        double right = rectangle_left + static_cast<double>(rectangle.width);
        double bottom = rectangle_top + static_cast<double>(rectangle.height);
        return (((left >= rectangle_left) && (left < right)) && (top >= rectangle_top)) && (top < bottom);
    }

    ui_runtime::ui_runtime() : state(make_unique<implementation>())
    {
        frame_map = {{WORLD_FRAME_NAME, pose_t{}}, {HEAD_FRAME_NAME, nullopt}, {BODY_FRAME_NAME, nullopt}, {LEFT_HAND_NAME, nullopt}, {RIGHT_HAND_NAME, nullopt}, {U"input_ui", nullopt}};
        pointer_map.emplace(LEFT_HAND_NAME, pointer_state_t{});
        pointer_map.emplace(RIGHT_HAND_NAME, pointer_state_t{});

        state->service.event_callback = [this](const json &message)
        {
            process_message(message);
        };

        measure = [this](const u32string &text, const font_t &face)
        {
            if(!state->text)
            {
                state->text = make_unique<::text_engine>();
            }

            return state->text->measure(text, face.family, face.size, face.bold, face.italic);
        };

        text_hit_test = [this](const u32string &text, const font_t &face, double x)
        {
            if(!state->text)
            {
                state->text = make_unique<::text_engine>();
            }

            return state->text->get_text_index(text, face.family, face.size, face.bold, face.italic, x);
        };

        get_clipboard = [this]() -> optional<u32string>
        {
            auto value = state->service.request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::clipboard_get)}});
            return value.is_string() ? optional<u32string>(convert_str_to_u32str(value.get<string>())) : nullopt;
        };

        set_clipboard = [this](const u32string &text)
        {
            return state->service.request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::clipboard_set)}, {get_common_key(common_key_t::text), convert_u32str_to_str(text)}}).get<bool>();
        };
    }

    ui_runtime::object_record_t &ui_runtime::get_record(const control_base &item)
    {
        return object_record_map.at(&item);
    }

    const ui_runtime::object_record_t &ui_runtime::get_record(const control_base &item) const
    {
        return object_record_map.at(&item);
    }

    bool ui_runtime::is_attached(const container_control &parent, const control &child) const
    {
        return parent.contains_child(child) && parent.is_child_active(child);
    }

    void ui_runtime::append_descendant_list(const container_control &parent, vector<control *> &result) const
    {
        for(auto child : parent.get_active_child_list())
        {
            if(!child->get_visible())
            {
                continue;
            }

            result.push_back(child);

            if(auto nested = dynamic_cast<container_control *>(child))
            {
                append_descendant_list(*nested, result);
            }
        }
    }

    shared_ptr<window> ui_runtime::get_window_by_id(uint64_t id) const
    {
        auto found = object_map.find(id);

        if(found == object_map.end())
        {
            return nullptr;
        }

        auto retained = found->second->weak_from_this().lock();
        return dynamic_pointer_cast<window>(retained ? retained : found->second);
    }

    shared_ptr<control> ui_runtime::get_widget(uint64_t id) const
    {
        auto found = object_map.find(id);

        if(found == object_map.end())
        {
            return nullptr;
        }

        auto retained = found->second->weak_from_this().lock();
        return dynamic_pointer_cast<control>(retained ? retained : found->second);
    }

    shared_ptr<container_control> ui_runtime::get_container(uint64_t id) const
    {
        auto found = object_map.find(id);

        if(found == object_map.end())
        {
            return nullptr;
        }

        auto retained = found->second->weak_from_this().lock();
        return dynamic_pointer_cast<container_control>(retained ? retained : found->second);
    }

    void ui_runtime::destroy(shared_ptr<control_base> item)
    {
        dispose(move(item));
    }

    void ui_runtime::detach_control(control &item)
    {
        if(auto parent = dynamic_cast<container_control *>(item.parent))
        {
            parent->remove_child(item);
        }
    }

    uint64_t ui_runtime::get_id(const control_base &item) const
    {
        return get_record(item).id;
    }

    shared_ptr<window> ui_runtime::get_owning_window(const control_base &item) const
    {
        const control_base *current = &item;

        while(current != nullptr)
        {
            auto id = get_id(*current);
            auto found = object_map.find(id);

            if(found == object_map.end())
            {
                return nullptr;
            }

            if(auto result = get_window_by_id(id))
            {
                return result;
            }

            if(current->parent == nullptr)
            {
                return nullptr;
            }

            current = current->parent;
        }

        return nullptr;
    }

    uint64_t ui_runtime::get_parent(const control_base &item) const
    {
        return (item.parent == nullptr) ? uint64_t{0u} : get_id(*item.parent);
    }

    uint64_t ui_runtime::get_revision(const control_base &item) const
    {
        return get_record(item).revision;
    }

    bool ui_runtime::is_disposed(const control_base &item) const
    {
        return item.disposed;
    }

    bool ui_runtime::is_internal(const window &item) const
    {
        auto value = dynamic_cast<const window *>(&item);
        return (value != nullptr) && value->internal;
    }

    bool ui_runtime::is_closed(const window &item) const
    {
        return item.closed;
    }

    bool ui_runtime::is_loaded(const window &item) const
    {
        return item.loaded;
    }

    bool ui_runtime::is_expanded(const combobox &item) const
    {
        return item.expanded;
    }

    void ui_runtime::set_internal(window &item, bool value)
    {
        item.internal = value;
    }

    void ui_runtime::notify_changed(control_base &item)
    {
        get_record(item).revision++;
        auto parent = item.parent;

        while(parent != nullptr)
        {
            get_record(*parent).revision++;
            parent = parent->parent;
        }
    }

    bool ui_runtime::emit_event(control_base &item, const u32string &name, event_container<event_data_t &> &handler_list, const json &data)
    {
        json payload = data;

        if(auto hand = payload.find("pointer"); (hand != payload.end()) && hand->is_string())
        {
            keyboard_modifier_t modifier;

            if(state->physical_keyboard && state->key_modifier)
            {
                modifier = *state->key_modifier;
            }

            payload["ctrl"] = state->physical_keyboard && payload.value("ctrl", modifier.ctrl);
            payload["shift"] = state->physical_keyboard && payload.value("shift", modifier.shift);
            payload["alt"] = state->physical_keyboard && payload.value("alt", modifier.alt);
            payload["meta"] = state->physical_keyboard && payload.value("meta", modifier.meta);
            auto pointer = pointer_map.find(convert_str_to_u32str(hand->get<string>()));
            auto widget = dynamic_cast<control *>(&item);

            if((pointer != pointer_map.end()) && widget)
            {
                auto &pointer_state = pointer->second;
                auto rectangle = get_absolute_rect(*widget);
                double origin_left = static_cast<double>(rectangle.left);
                double origin_top = static_cast<double>(rectangle.top);
                auto ancestor = dynamic_cast<const control *>(widget->get_parent());

                while(ancestor != nullptr)
                {
                    if(dynamic_cast<const scrollpanel *>(ancestor) != nullptr)
                    {
                        auto content = scrollpanel::get_unclipped_rectangle(*widget);
                        origin_left = content.left;
                        origin_top = content.top;
                        break;
                    }

                    ancestor = dynamic_cast<const control *>(ancestor->get_parent());
                }

                if(pointer_state.hover)
                {
                    if(!payload.contains("left"))
                    {
                        payload["left"] = pointer_state.hover->left;
                    }

                    if(!payload.contains("top"))
                    {
                        payload["top"] = pointer_state.hover->top;
                    }
                }

                payload["x"] = payload.value("left", origin_left) - origin_left;
                payload["y"] = payload.value("top", origin_top) - origin_top;
                payload[get_common_key(common_key_t::hand)] = *hand;

                if(!payload.contains("captured"))
                {
                    payload["captured"] = pointer_state.capture && ((pointer_state.capture->control == get_id(item)) || ((pointer_state.capture->control == 0u) && (pointer_state.capture->window == get_id(item))));
                }
            }
        }

        event_data_t local{item, decode_event_property_container(payload)};
        local.name = name;
        item.process_input(local);
        handler_list.call(item, local);

        auto get_flag = [&local](const u32string &key)
        {
            if(!local.data.contains(key))
            {
                return false;
            }

            const auto &value = local.data.get_value(key);
            return holds_alternative<bool>(value) && std::get<bool>(value);
        };

        return (name == U"closing") ? get_flag(U"cancel") : get_flag(U"handled");
    }

    void ui_runtime::insert(container_control &item, control &child, size_t index, const u32string &text)
    {
        item.insert_child(index, child, text);
    }

    void ui_runtime::add(container_control &item, control &child)
    {
        insert(item, child, item.get_child_count());
    }

    void ui_runtime::set_child_text(container_control &item, control &child, const u32string &text)
    {
        item.set_child_text(child, text);
    }

    void ui_runtime::remove(container_control &item, control &child)
    {
        item.remove_child(child);
    }

    void ui_runtime::show(window &item)
    {
        REQUIRE(!item.closed && !item.closing, error_key_t::window_closing);
        REQUIRE(!(component_session || component_registration_pending) || item.get_auxiliary(), error_key_t::invalid_input_provider_role);

        if(item.get_visible() && item.loaded)
        {
            return;
        }

        register_window(item);

        if(auto retained = item.weak_from_this().lock())
        {
            object_map.at(get_id(item)) = std::move(retained);
        }

        if((!item.loaded && !item.get_auxiliary()) && !item.physical_scale_configured)
        {
            uint64_t source_id = item.owner;

            if((source_id == 0u) && item.get_reference_object().is_window())
            {
                source_id = item.get_reference_object().window;
            }

            if(source_id == 0u)
            {
                source_id = get_input_window();
            }

            if(auto source = get_window_by_id(source_id); ((source && (source.get() != &item)) && !source->get_closed()) && !source->get_disposed())
            {
                item.set_physical_scale(source->get_physical_scale());
            }
        }

        if(!state->console_signal)
        {
            state->console_signal.emplace();
        }

        item.control::set_visible(true);

        if(!item.loaded)
        {
            item.loaded = true;
            emit_event(item, U"load", item.on_load);

            if((item.get_startup_position() == startup_position_t::center) && !item.get_auxiliary())
            {
                item.startup_position_applied = false;
            }
        }

        if((item.closed || item.closing) || (item.get_disposed() || !item.get_visible()))
        {
            return;
        }

        apply_startup_position(item);

        if((item.closed || item.closing) || (item.get_disposed() || !item.get_visible()))
        {
            return;
        }

        notify_changed(item);
        emit_event(item, U"shown", item.on_shown);
    }

    void ui_runtime::finish_dialog(window &item, const json &result)
    {
        if(!item.dialog)
        {
            return;
        }

        auto owner = get_window_by_id(item.owner);
        item.dialog_result = result;
        item.dialog = false;
        item.owner = 0u;

        if(owner && !owner->get_disposed())
        {
            notify_changed(*owner);
        }

        auto completion = std::move(item.pending_dialog);

        if(completion)
        {
            completion->finish(result);
        }

        notify_changed(item);
        emit_event(item, U"dialog_finished", item.on_dialog_finished, {{"result", result}});
    }

    void ui_runtime::clear(container_control &item)
    {
        item.clear_child_list();
    }

    optional<pose_t> ui_runtime::get_reference(const window &item) const
    {
        optional<pose_t> transform;

        if(auto found = reference_pose_map.find(get_id(item)); found != reference_pose_map.end())
        {
            return found->second;
        }

        const auto &reference_object = item.get_reference_object();

        if(reference_object.is_window())
        {
            auto parent = get_window_by_id(reference_object.window);

            if(parent)
            {
                transform = get_anchor(*parent);
            }
        }
        else
        {
            u32string frame = get_reference_object_type_name(reference_object.type);
            auto found = frame_map.find(frame);

            if(found != frame_map.end())
            {
                transform = found->second;

                if(transform && (reference_object.type == reference_object_type_t::world))
                {
                    transform = world_origin * (*transform);
                }
            }
        }

        return transform;
    }

    optional<pose_t> ui_runtime::get_anchor(const window &item) const
    {
        if(has_tracking)
        {
            auto reference = get_reference(item);

            if(!reference || item.get_closed())
            {
                return nullopt;
            }

            return (*reference) * pose_t{item.get_position(), item.orientation};
        }

        vector<const window *> chain;
        unordered_set<uint64_t> visited;
        auto current = &item;

        while(current)
        {
            const auto &current_record = get_record(*current);

            if(current->closed || !visited.insert(current_record.id).second)
            {
                return nullopt;
            }

            chain.push_back(current);

            if(!current->get_reference_object().is_window())
            {
                break;
            }

            auto parent = get_window_by_id(current->get_reference_object().window);

            if(!parent || parent->closed)
            {
                return nullopt;
            }

            current = parent.get();
        }

        auto root = chain.back();
        auto transform = get_reference(*root);

        if(!transform)
        {
            return nullopt;
        }

        for(auto iterator = chain.rbegin();iterator != chain.rend();iterator++)
        {
            auto node = *iterator;
            transform = (*transform) * pose_t{node->get_position(), node->orientation};
        }

        return transform;
    }

    bool ui_runtime::apply_startup_position(window &item)
    {
        if(item.startup_position_applied)
        {
            return true;
        }

        if((item.get_startup_position() == startup_position_t::none) || item.get_auxiliary())
        {
            item.startup_position_applied = true;
            return true;
        }

        auto head = frame_map.find(HEAD_FRAME_NAME);

        if((!has_tracking || (head == frame_map.end())) || !head->second)
        {
            return false;
        }

        const auto &reference_object = item.get_reference_object();

        if(reference_object.is_window())
        {
            auto parent = get_window_by_id(reference_object.window);

            if(!parent || !parent->startup_position_applied)
            {
                return false;
            }
        }

        if(item.dialog)
        {
            auto owner = get_window_by_id(item.owner);

            if(!owner || !owner->startup_position_applied)
            {
                return false;
            }
        }

        auto reference = get_reference(item);

        if(!reference)
        {
            return false;
        }

        double distance = max(STARTUP_WINDOW_DISTANCE, max(item.get_physical_width(), item.get_physical_height()));

        if(item.dialog)
        {
            auto owner = get_window_by_id(item.owner);
            auto owner_pose = owner ? get_world_pose(*owner) : optional<pose_t>{};

            if(owner_pose)
            {
                double owner_depth = -head->second->get_inverse().transform_point(owner_pose->position).z;

                if(owner_depth > STARTUP_DIALOG_DEPTH_OFFSET)
                {
                    distance = min(distance, owner_depth - min(STARTUP_DIALOG_DEPTH_OFFSET, owner_depth * 0.5));
                }
            }
        }

        pose_t offset{vec3_t{-item.get_physical_width() * 0.5, item.get_physical_height() * 0.5, -distance}, quat_t{}};
        pose_t anchor = (*head->second) * offset;
        item.startup_position_applied = true;

        try
        {
            change_transform(item, reference->get_inverse() * anchor, U"startup_position");
        }
        catch(...)
        {
            item.startup_position_applied = false;
            throw;
        }

        return !item.closed && !item.get_disposed();
    }

    void ui_runtime::dispose(shared_ptr<control_base> item)
    {
        if(item->disposed)
        {
            return;
        }

        if(auto surface = dynamic_pointer_cast<window>(item))
        {
            close(surface, "cancel", U"dispose", true);
        }

        if(auto container = dynamic_pointer_cast<container_control>(item))
        {
            container->clear_child_list();
        }

        if(auto child = dynamic_pointer_cast<control>(item))
        {
            cancel_control(get_id(*child));

            if(auto parent = dynamic_cast<container_control *>(child->parent))
            {
                parent->remove_child(*child);
            }
        }

        item->disposed = true;
        emit_event(*item, U"disposed", item->on_disposed);
    }

    void ui_runtime::hide(window &item)
    {
        auto &metadata = get_record(item);

        if(item.closed)
        {
            return;
        }

        bool visible = item.get_visible();
        item.control::set_visible(false);
        auto copy = window_list;

        for(auto id : copy)
        {
            if(auto child = get_window_by_id(id); child && (child->owner == metadata.id))
            {
                close(child, "cancel", U"owner_hidden", true);
            }
        }

        cancel_window(metadata.id);
        finish_dialog(item, "cancel");
        notify_changed(item);

        if(visible)
        {
            emit_event(item, U"hidden", item.on_hidden);
        }
    }

    void ui_runtime::close(shared_ptr<window> item, const json &result, const u32string &reason, bool force, reply respond)
    {
        if(!item)
        {
            if(respond)
            {
                respond(false);
            }

            return;
        }

        auto &metadata = get_record(*item);

        if(item->closed)
        {
            if(respond)
            {
                respond(true);
            }

            return;
        }

        if(item->closing && !force)
        {
            if(respond)
            {
                respond(false);
            }

            return;
        }

        item->closing = true;

        try
        {
            if(!force && emit_event(*item, U"closing", item->on_closing, {{"reason", convert_u32str_to_str(reason)}}))
            {
                item->closing = false;

                if(respond)
                {
                    respond(false);
                }

                return;
            }

            auto copy = window_list;

            for(auto id : copy)
            {
                if(auto child = get_window_by_id(id); child && (child->owner == metadata.id))
                {
                    close(child, "cancel", U"owner_closed", true);
                }
            }

            for(auto id : copy)
            {
                if(auto child = get_window_by_id(id); (child && (child->get_reference_object().window == metadata.id)) && !child->closed)
                {
                    auto transform = get_anchor(*child);
                    child->set_reference_object(reference_object_t{});

                    if(transform)
                    {
                        change_transform(*child, world_origin.get_inverse() * (*transform), U"reference_closed");
                    }
                    else
                    {
                        hide(*child);
                    }

                    notify_changed(*child);
                }
            }

            cancel_window(metadata.id);
            auto surface = state->surface_map.find(metadata.id);
            bool has_surface = (surface != state->surface_map.end()) && surface->second.submitted;

            if(has_surface)
            {
                send_request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::surface_close)}, {get_common_key(common_key_t::window), metadata.id}});
            }

            state->surface_map.erase(metadata.id);
            item->closed = true;
            object_map.at(metadata.id) = shared_ptr<control_base>(shared_ptr<control_base>{}, item.get());
            item->closing = false;
            item->control::set_visible(false);
            erase(window_list, metadata.id);

            if(!get_has_window())
            {
                state->console_signal.reset();
            }

            finish_dialog(*item, result);
            notify_changed(*item);
            emit_event(*item, U"closed", item->on_closed, {{"reason", convert_u32str_to_str(reason)}});

            if(respond)
            {
                respond(true);
            }
        }
        catch(...)
        {
            item->closing = false;
            throw;
        }
    }

    optional<pose_t> ui_runtime::get_world_pose(const window &item) const
    {
        auto transform = get_anchor(item);

        if(!transform)
        {
            return nullopt;
        }

        double width = item.get_physical_width();
        double height = item.get_physical_height();
        return (*transform) * pose_t{{width * 0.5, -height * 0.5, 0.0}, quat_t{}};
    }

    void ui_runtime::reparent(window &item, const reference_object_t &reference_object, bool keep_world)
    {
        auto &metadata = get_record(item);
        REQUIRE(!item.closed, error_key_t::window_closed);

        if(!reference_object.is_window())
        {
            REQUIRE(frame_map.contains(get_reference_object_type_name(reference_object.type)), error_key_t::unknown_reference_object);
        }
        else
        {
            auto parent = get_window_by_id(reference_object.window);
            REQUIRE(parent && !parent->closed, error_key_t::invalid_reference_owner);
            unordered_set<uint64_t> visited{metadata.id};

            while(parent)
            {
                REQUIRE(visited.insert(get_id(*parent)).second, error_key_t::cyclic_reference_object);
                parent = parent->get_reference_object().is_window() ? get_window_by_id(parent->get_reference_object().window) : nullptr;
            }
        }

        auto world = get_anchor(item);
        REQUIRE(!keep_world || world.has_value(), error_key_t::reference_not_tracked);
        auto old_reference = item.get_reference_object();
        bool had_reference_pose = reference_pose_map.contains(metadata.id);
        auto old_reference_pose = had_reference_pose ? reference_pose_map.at(metadata.id) : optional<pose_t>{};
        item.set_reference_object(reference_object);
        auto target = get_reference(item);

        if(keep_world && (!target || !world))
        {
            item.set_reference_object(old_reference);

            if(had_reference_pose)
            {
                reference_pose_map.insert_or_assign(metadata.id, old_reference_pose);
            }

            fail(error_key_t::reference_not_tracked);
        }

        if(keep_world)
        {
            change_transform(item, target->get_inverse() * (*world), U"reparent");
        }

        cancel_window(metadata.id, true);
    }

    shared_ptr<window> ui_runtime::get_blocking_dialog(const window &item) const
    {
        if(item.internal)
        {
            return {};
        }

        for(auto iterator = window_list.rbegin();iterator != window_list.rend();iterator++)
        {
            auto dialog = get_window_by_id(*iterator);

            if(((!dialog || !dialog->dialog) || (!dialog->get_visible() || dialog->closed)) || (dialog->owner != get_id(item)))
            {
                continue;
            }

            return dialog;
        }

        return {};
    }

    bool ui_runtime::is_blocked(const window &item) const
    {
        return get_blocking_dialog(item) != nullptr;
    }

    bool ui_runtime::is_interactable(const window &item) const
    {
        return ((((item.loaded && !item.closed) && !item.closing) && item.get_visible()) && item.get_enabled()) && !is_blocked(item);
    }

    bool ui_runtime::is_interactable(const control &item) const
    {
        if(auto surface = dynamic_cast<const window *>(&item))
        {
            return !item.disposed && is_interactable(*surface);
        }

        if((item.disposed || !item.get_enabled()) || !item.get_visible())
        {
            return false;
        }

        const control *current = &item;

        while(true)
        {
            uint64_t parent_id = get_parent(*current);

            if(parent_id == 0u)
            {
                return false;
            }

            auto parent = get_container(parent_id);

            if(!parent || !is_attached(*parent, *current))
            {
                return false;
            }

            if(auto w = dynamic_pointer_cast<window>(parent))
            {
                return is_interactable(*w);
            }

            if((!parent->get_visible() || !parent->get_enabled()) || parent->disposed)
            {
                return false;
            }

            current = parent.get();
        }
    }

    rectangle_t ui_runtime::get_absolute_rect(const control &item) const
    {
        if(dynamic_cast<const window *>(&item) != nullptr)
        {
            const auto &rectangle = item.get_rect();
            return rectangle_t{0u, 0u, rectangle.width, rectangle.height};
        }

        auto ancestor = dynamic_cast<const control *>(item.get_parent());

        while(ancestor != nullptr)
        {
            if(dynamic_cast<const scrollpanel *>(ancestor) != nullptr)
            {
                return scrollpanel::get_clipped_rectangle(item);
            }

            ancestor = dynamic_cast<const control *>(ancestor->get_parent());
        }

        if(item.parent != nullptr)
        {
            auto parent = dynamic_cast<const container_control *>(item.parent);

            if(parent != nullptr)
            {
                auto managed = parent->get_managed_child_rectangle(item, get_absolute_rect(*parent));

                if(managed)
                {
                    return *managed;
                }
            }
        }

        rectangle_t result = item.get_rect();
        const control *current = &item;

        while(get_parent(*current) != 0u)
        {
            auto parent = get_widget(get_parent(*current));

            if(!parent || dynamic_pointer_cast<window>(parent))
            {
                break;
            }

            auto owner = (parent->parent == nullptr) ? nullptr : dynamic_cast<const container_control *>(parent->parent);

            if(owner != nullptr)
            {
                auto managed = owner->get_managed_child_rectangle(*parent, get_absolute_rect(*owner));

                if(managed)
                {
                    result.left = get_coordinate_sum(result.left, managed->left);
                    result.top = get_coordinate_sum(result.top, managed->top);
                    break;
                }
            }

            result.left = get_coordinate_sum(result.left, parent->get_rect().left);
            result.top = get_coordinate_sum(result.top, parent->get_rect().top);
            current = parent.get();
        }

        return result;
    }

    vector<control *> ui_runtime::get_descendant_list(const window &item) const
    {
        vector<control *> result;
        append_descendant_list(item, result);
        return result;
    }

    bool ui_runtime::is_eligible(const window &item, const u32string &hand) const
    {
        auto current = &item;
        unordered_set<uint64_t> visited_window_id_set;

        while(current->get_reference_object().is_window())
        {
            if(!visited_window_id_set.insert(current->get_id()).second)
            {
                return false;
            }

            auto parent = get_window_by_id(current->get_reference_object().window);

            if(!parent)
            {
                return false;
            }

            current = parent.get();
        }

        reference_object_type_t type = current->get_reference_object().type;

        if(type == reference_object_type_t::right)
        {
            return hand == U"left";
        }

        if(type == reference_object_type_t::left)
        {
            return hand == U"right";
        }

        return true;
    }

    void ui_runtime::tick(double elapsed)
    {
        auto copy = window_list;

        for(auto id : copy)
        {
            if(auto item = get_window_by_id(id); item && !is_interactable(*item))
            {
                cancel_window(id);
            }
        }

        auto focused = get_widget(focus);

        if((focus != 0u) && (!focused || !is_interactable(*focused)))
        {
            set_focus(0u);
        }

        update_pointer_scroll(elapsed);
        sync_input_selector();
        sync_input_ui();
        sync_input_bar();
    }

    void ui_runtime::shutdown()
    {
        if(stopped)
        {
            return;
        }

        stopped = true;
        exception_ptr failure;

        try
        {
            set_focus(0u);
        }
        catch(...)
        {
            failure = current_exception();
        }

        try
        {
            release_input_bar(true);
        }
        catch(...)
        {
            if(!failure)
            {
                failure = current_exception();
            }
        }

        auto copy = window_list;

        for(auto id : copy)
        {
            try
            {
                if(auto item = get_window_by_id(id))
                {
                    close(item, "cancel", U"shutdown", true);
                }
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }
        }

        auto retained = std::move(object_map);
        window_list.clear();
        retained.clear();

        try
        {
            state->service.close();
        }
        catch(...)
        {
            if(!failure)
            {
                failure = current_exception();
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }
    }
}