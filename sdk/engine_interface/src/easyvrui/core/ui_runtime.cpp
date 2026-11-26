#include "ui_runtime.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/common/require.h"
#include "easyvrui/serialization/protocol_key.h"
#include "ui_runtime_state.h"
#include "internal/control_access.h"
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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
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

    ::text_engine &ui_runtime::get_text_engine()
    {
        if(!state->text)
        {
            state->text = make_unique<::text_engine>();
        }

        return *state->text;
    }

    ui_runtime::ui_runtime() : state(make_unique<implementation>())
    {
        frame_map = {{WORLD_FRAME_NAME, pose_t{}}, {HEAD_FRAME_NAME, nullopt}, {BODY_FRAME_NAME, nullopt}, {LEFT_HAND_NAME, nullopt}, {RIGHT_HAND_NAME, nullopt}};
        pointer_map.emplace(LEFT_HAND_NAME, pointer_state_t{});
        pointer_map.emplace(RIGHT_HAND_NAME, pointer_state_t{});

        state->service.event_callback = [this](const json &message)
        {
            process_message(message);
        };

        measure = [this](const u32string &text, const font_t &face)
        {
            return get_text_engine().measure(text, face.family, face.size, face.bold, face.italic);
        };

        text_hit_test = [this](const u32string &text, const font_t &face, double x)
        {
            return get_text_engine().get_text_index(text, face.family, face.size, face.bold, face.italic, x);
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
        return parent.get_control_list().contains(child) && control_access::is_control_active(parent, child);
    }

    void ui_runtime::append_descendant_list(const container_control &parent, vector<control *> &result) const
    {
        for(auto child : control_access::get_active_control_list(parent))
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
            parent->get_control_list().remove(item);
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

    control_input_event_args_t ui_runtime::dispatch_input(control_base &item, control_input_type_t type, const json &data)
    {
        control_input_event_args_t local;
        local.type = type;
        local.cancelled = data.value("cancelled", false);

        if(type == control_input_type_t::none)
        {
            return local;
        }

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

                if(payload.contains("left") && payload.contains("top"))
                {
                    payload["x"] = payload.at("left").get<double>() - origin_left;
                    payload["y"] = payload.at("top").get<double>() - origin_top;
                }

                payload[get_common_key(common_key_t::hand)] = *hand;

                if(!payload.contains("captured"))
                {
                    payload["captured"] = pointer_state.capture && ((pointer_state.capture->control == get_id(item)) || ((pointer_state.capture->control == 0u) && (pointer_state.capture->window == get_id(item))));
                }
            }
        }

        local.hand = convert_str_to_u32str(payload.value("hand", payload.value("pointer", string{})));
        local.key = convert_str_to_u32str(payload.value("key", string{}));
        local.text = convert_str_to_u32str(payload.value("text", string{}));
        local.left = payload.value("left", 0.0);
        local.top = payload.value("top", 0.0);
        local.x = payload.value("x", 0.0);
        local.y = payload.value("y", 0.0);
        local.steps = payload.value("steps", int64_t{0});
        local.horizontal = payload.value("horizontal", false);
        local.shift = payload.value("shift", false);
        local.ctrl = payload.value("ctrl", false);
        local.alt = payload.value("alt", false);
        local.meta = payload.value("meta", false);
        local.captured = payload.value("captured", false);
        local.has_position = payload.contains("left") && payload.contains("top");
        local.has_local_position = payload.contains("x") && payload.contains("y");
        item.process_input(local);
        return local;
    }

    void ui_runtime::show(window &item, bool visible)
    {
        REQUIRE(!item.closed && !item.closing, error_key_t::window_closing);

        if(component_session || component_registration_pending)
        {
            item.set_auxiliary(true);
            REQUIRE(!item.closed && !item.closing, error_key_t::window_closing);
        }

        if(item.loaded && (item.get_visible() || !visible))
        {
            return;
        }

        register_window(item);

        if(auto retained = item.weak_from_this().lock())
        {
            object_map.at(get_id(item)) = std::move(retained);
        }

        if(!item.loaded && !item.get_auxiliary())
        {
            for(uint64_t source_id : {item.owner, state->dispatch_window, state->loading_window, get_input_window(), active})
            {
                auto source = get_window_by_id(source_id);

                if(((source && (source.get() != &item)) && !source->get_closed()) && (((!source->get_disposed() && source->get_loaded()) && source->get_visible()) && !source->get_auxiliary()))
                {
                    item.startup_owner = source_id;
                    break;
                }
            }

            if(item.startup_owner == 0u)
            {
                for(auto iterator = window_list.rbegin();iterator != window_list.rend();iterator++)
                {
                    auto source = get_window_by_id(*iterator);

                    if(((source && (source.get() != &item)) && !source->get_closed()) && (((!source->get_disposed() && source->get_loaded()) && source->get_visible()) && !source->get_auxiliary()))
                    {
                        item.startup_owner = *iterator;
                        break;
                    }
                }
            }

            if(!item.physical_scale_configured)
            {
                if(auto source = get_window_by_id(item.startup_owner))
                {
                    item.set_physical_scale(source->get_physical_scale());
                }
            }
        }

        if(!state->console_signal)
        {
            state->console_signal.emplace();
        }

        auto &metadata = get_record(item);
        uint64_t visibility_generation = metadata.visibility_generation + uint64_t{1u};
        metadata.visibility_generation = visibility_generation;
        item.control::set_visible(visible);

        if(((item.closed || item.closing) || item.get_disposed()) || (metadata.visibility_generation != visibility_generation))
        {
            return;
        }

        if(!item.loaded)
        {
            item.loaded = true;
            uint64_t previous_loading_window = exchange(state->loading_window, get_id(item));

            try
            {
                emit_event(item, control_input_type_t::none, item.on_load);
            }
            catch(...)
            {
                state->loading_window = previous_loading_window;
                throw;
            }

            state->loading_window = previous_loading_window;

            if((item.get_startup_position() == startup_position_t::center) && !item.get_auxiliary())
            {
                item.startup_position_applied = false;
            }
        }

        if(!visible && !(item.get_closed() || item.get_disposed()))
        {
            notify_changed(item);
        }

        if(((item.closed || item.closing) || (item.get_disposed() || !item.get_visible())) || (metadata.visibility_generation != visibility_generation))
        {
            return;
        }

        apply_startup_position(item);

        if(((item.closed || item.closing) || (item.get_disposed() || !item.get_visible())) || (metadata.visibility_generation != visibility_generation))
        {
            return;
        }

        notify_changed(item);
        emit_event(item, control_input_type_t::none, item.on_shown);
    }

    void ui_runtime::finish_dialog(window &item, dialog_result_t result)
    {
        if(!item.dialog)
        {
            return;
        }

        auto owner = get_window_by_id(item.owner);

        if(result != dialog_result_t::none)
        {
            item.dialog_result = result;
        }
        else if(item.dialog_result == dialog_result_t::none)
        {
            item.dialog_result = dialog_result_t::cancel;
        }

        item.dialog = false;
        item.owner = 0u;

        if(owner && !owner->get_disposed())
        {
            notify_changed(*owner);
        }

        notify_changed(item);
    }

    optional<pose_t> ui_runtime::get_reference(const window &item) const
    {
        optional<pose_t> transform;

        if(auto found = reference_pose_map.find(get_id(item)); found != reference_pose_map.end())
        {
            return found->second;
        }

        if(item.get_auxiliary())
        {
            return nullopt;
        }

        const auto &reference_object = item.get_reference_object();
        u32string frame = get_reference_object_name(reference_object);
        auto found = frame_map.find(frame);

        if(found != frame_map.end())
        {
            transform = found->second;

            if(transform && (reference_object == reference_object_t::world))
            {
                transform = world_origin * (*transform);
            }
        }

        return transform;
    }

    optional<pose_t> ui_runtime::get_anchor(const window &item) const
    {
        auto transform = get_reference(item);

        if(!transform || item.get_closed())
        {
            return nullopt;
        }

        return (*transform) * pose_t{item.get_position(), item.orientation};
    }

    optional<pose_t> ui_runtime::get_startup_center(const window &item, const pose_t &head) const
    {
        auto owner = get_window_by_id(item.dialog ? item.owner : item.startup_owner);

        if(owner && (owner->get_closed() || owner->get_disposed()))
        {
            owner.reset();
        }

        double distance = max(STARTUP_WINDOW_DISTANCE, max(item.get_physical_width(), item.get_physical_height()));
        pose_t center = head * pose_t{vec3_t{0.0, 0.0, -distance}, quat_t{}};

        if(owner && !owner->get_closed())
        {
            if(!owner->startup_position_applied)
            {
                return nullopt;
            }

            auto owner_center = get_world_pose(*owner);

            if(!owner_center)
            {
                return nullopt;
            }

            center = *owner_center;
        }
        else if(item.dialog && (item.owner != 0u))
        {
            return nullopt;
        }

        pose_t inverse = center.get_inverse();
        double head_depth = inverse.transform_point(head.position).z;
        double direction = (head_depth < 0.0) ? -1.0 : 1.0;
        double eye_distance = abs(head_depth);
        double depth = owner ? min(STARTUP_DEPTH_OFFSET, eye_distance * 0.5) : 0.0;
        const double NORMAL_TOLERANCE = sqrt(numeric_limits<double>::epsilon());
        auto copy = window_list;

        for(uint64_t id : copy)
        {
            auto candidate = get_window_by_id(id);

            if(((!candidate || (candidate.get() == &item)) || (candidate->get_auxiliary() || candidate->get_closed())) || (!candidate->get_visible() || !candidate->startup_position_applied))
            {
                continue;
            }

            auto candidate_center = get_world_pose(*candidate);

            if(!candidate_center)
            {
                continue;
            }

            pose_t relative = inverse * (*candidate_center);
            vec3_t normal = relative.rotation.rotate(vec3_t{0.0, 0.0, 1.0});

            if(abs(abs(normal.z) - 1.0) > NORMAL_TOLERANCE)
            {
                continue;
            }

            vec3_t horizontal = relative.rotation.rotate(vec3_t{1.0, 0.0, 0.0});
            vec3_t vertical = relative.rotation.rotate(vec3_t{0.0, 1.0, 0.0});
            double half_width = ((abs(horizontal.x) * candidate->get_physical_width()) + (abs(vertical.x) * candidate->get_physical_height())) * 0.5;
            double half_height = ((abs(horizontal.y) * candidate->get_physical_width()) + (abs(vertical.y) * candidate->get_physical_height())) * 0.5;

            if((abs(relative.position.x) >= (half_width + (item.get_physical_width() * 0.5))) || (abs(relative.position.y) >= (half_height + (item.get_physical_height() * 0.5))))
            {
                continue;
            }

            double candidate_depth = relative.position.z * direction;

            if(candidate_depth < eye_distance)
            {
                double separation = min(STARTUP_DEPTH_OFFSET, (eye_distance - candidate_depth) * 0.5);
                depth = max(depth, candidate_depth + separation);
            }
        }

        center.position = center.transform_point(vec3_t{0.0, 0.0, depth * direction});
        return center;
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

        auto reference = get_reference(item);
        auto center = get_startup_center(item, *head->second);

        if(!reference || !center)
        {
            return false;
        }

        pose_t anchor = (*center) * pose_t{vec3_t{-item.get_physical_width() * 0.5, item.get_physical_height() * 0.5, 0.0}, quat_t{}};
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
        if(item->disposed || item->disposing)
        {
            return;
        }

        item->disposing = true;

        try
        {
            if(auto surface = dynamic_pointer_cast<window>(item))
            {
                close(surface, dialog_result_t::cancel, U"dispose", true);
            }

            if(auto container = dynamic_pointer_cast<container_control>(item))
            {
                container->get_control_list().clear();
            }

            if(auto child = dynamic_pointer_cast<control>(item))
            {
                cancel_control(get_id(*child));

                if(auto parent = dynamic_cast<container_control *>(child->parent))
                {
                    parent->get_control_list().remove(*child);
                }
            }
        }
        catch(...)
        {
            item->disposing = false;
            throw;
        }

        item->disposed = true;
        item->disposing = false;
        emit_event(*item, control_input_type_t::none, item->on_disposed);
    }

    void ui_runtime::hide(window &item)
    {
        auto &metadata = get_record(item);

        if(item.closed)
        {
            return;
        }

        bool visible = item.get_visible();
        uint64_t visibility_generation = metadata.visibility_generation + uint64_t{1u};
        metadata.visibility_generation = visibility_generation;
        item.control::set_visible(false);

        if((item.closed || item.get_visible()) || (metadata.visibility_generation != visibility_generation))
        {
            return;
        }

        auto copy = window_list;

        for(auto id : copy)
        {
            if(auto child = get_window_by_id(id); child && (child->owner == metadata.id))
            {
                close(child, dialog_result_t::cancel, U"owner_hidden", true);
            }
        }

        cancel_window(metadata.id);

        if((item.closed || item.get_visible()) || (metadata.visibility_generation != visibility_generation))
        {
            return;
        }

        finish_dialog(item, dialog_result_t::cancel);
        notify_changed(item);

        if(visible)
        {
            emit_event(item, control_input_type_t::none, item.on_hidden);
        }
    }

    void ui_runtime::close(shared_ptr<window> item, dialog_result_t result, const u32string &reason, bool force, reply respond)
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

        if(item->closing && (!force || metadata.close_committing))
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
            bool cancelled = !force && emit_event(*item, control_input_type_t::none, item->on_closing, {{"reason", convert_u32str_to_str(reason)}});

            if(item->closed || cancelled)
            {
                item->closing = false;

                if(respond)
                {
                    respond(item->closed);
                }

                return;
            }

            metadata.close_committing = true;
            auto copy = window_list;

            for(auto id : copy)
            {
                if(auto child = get_window_by_id(id); child && (child->owner == metadata.id))
                {
                    close(child, dialog_result_t::cancel, U"owner_closed", true);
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
            metadata.close_committing = false;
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
            emit_event(*item, control_input_type_t::none, item->on_closed, {{"reason", convert_u32str_to_str(reason)}});

            if(respond)
            {
                respond(true);
            }
        }
        catch(...)
        {
            metadata.close_committing = false;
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

    void ui_runtime::reparent(window &item, reference_object_t reference_object, bool keep_world)
    {
        auto &metadata = get_record(item);
        REQUIRE(!item.closed, error_key_t::window_closed);
        REQUIRE(!get_reference_object_name(reference_object).empty(), error_key_t::unknown_reference_object);
        REQUIRE(frame_map.contains(get_reference_object_name(reference_object)), error_key_t::unknown_reference_object);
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
        if(auto surface = dynamic_cast<const window *>(&item))
        {
            return surface->get_surface_rectangle();
        }

        vector<const control *> path{&item};
        auto ancestor = dynamic_cast<const control *>(item.parent);

        while(ancestor != nullptr)
        {
            if(dynamic_cast<const scrollpanel *>(ancestor) != nullptr)
            {
                return scrollpanel::get_clipped_rectangle(item);
            }

            path.push_back(ancestor);
            ancestor = dynamic_cast<const control *>(ancestor->parent);
        }

        auto root = path.back();
        auto surface = dynamic_cast<const window *>(root);
        rectangle_t result = surface ? surface->get_surface_rectangle() : root->get_rect();

        for(size_t index = path.size() - size_t{1u};index > 0u;index--)
        {
            const auto &child = *path[index - size_t{1u}];
            auto parent = dynamic_cast<const container_control *>(path[index]);

            if(parent)
            {
                auto managed = control_access::get_managed_control_rectangle(*parent, child, result);

                if(managed)
                {
                    result = *managed;
                    continue;
                }
            }

            auto local = child.get_rect();
            result = {get_coordinate_sum(result.left, local.left), get_coordinate_sum(result.top, local.top), local.width, local.height};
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
        if(item.get_auxiliary())
        {
            return true;
        }

        reference_object_t type = item.get_reference_object();

        if(type == reference_object_t::right)
        {
            return hand == U"left";
        }

        if(type == reference_object_t::left)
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
                    close(item, dialog_result_t::cancel, U"shutdown", true);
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