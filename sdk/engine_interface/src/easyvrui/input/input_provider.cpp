#include "input_provider.h"
#include "application.h"
#include "client/connection.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "core/ui_runtime.h"
#include "serialization/property_encode.h"
#include "serialization/protocol_key.h"
#include <utility>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    input_event_type_t input_event_t::get_type() const
    {
        if(event_type == get_event_type_key(event_type_key_t::key_down))
        {
            return input_event_type_t::key_down;
        }

        if(event_type == get_event_type_key(event_type_key_t::key_up))
        {
            return input_event_type_t::key_up;
        }

        if(event_type == get_event_type_key(event_type_key_t::ime_submit))
        {
            return input_event_type_t::ime_submit;
        }

        return input_event_type_t::unknown;
    }

    input_provider::input_provider() = default;

    input_provider::~input_provider()
    {
        lifetime.reset();

        if(get_current_provider() == this)
        {
            get_current_provider() = nullptr;
        }
    }

    input_provider *&input_provider::get_current_provider()
    {
        thread_local input_provider *provider = nullptr;
        return provider;
    }

    const input_ui_state_t &input_provider::get_state() const
    {
        return state;
    }

    input_role_t input_provider::get_role() const
    {
        return role;
    }

    bool input_provider::get_draining() const
    {
        return draining;
    }

    const vector<provider_info_t> &input_provider::get_provider_list() const
    {
        return provider_list;
    }

    void input_provider::register_provider(input_role_t selected_role, bool default_provider, const u32string &name, const u32string &language)
    {
        REQUIRE((selected_role == input_role_t::layout) || (selected_role == input_role_t::ime), error_key_t::invalid_input_provider_role);
        REQUIRE((!registered && !registering) && (get_current_provider() == nullptr), error_key_t::invalid_input_provider_role);

        if((!name.empty()) && ui_runtime::get_current().get_session_name().empty())
        {
            ui_runtime::get_current().set_session_name(name);
        }

        role = selected_role;
        registering = true;
        get_current_provider() = this;
        weak_ptr<uint8_t> owner = lifetime;

        try
        {
            ui_runtime::get_current().prepare_provider_registration([this, owner, selected_role, default_provider, name, language](const json &prepared)
            {
                if(owner.expired())
                {
                    ui_runtime::get_current().complete_provider_registration(false);
                    return;
                }

                if(!prepared.value(get_response_key(response_key_t::ok), false))
                {
                    registering = false;
                    registered = false;
                    get_current_provider() = nullptr;
                    ui_runtime::get_current().complete_provider_registration(false);
                    return;
                }

                try
                {
                    json request{{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_register)}, {get_request_key(request_key_t::role), (selected_role == input_role_t::layout) ? get_provider_role_key(provider_role_key_t::layout) : get_provider_role_key(provider_role_key_t::ime)}, {get_request_key(request_key_t::default_provider), default_provider}, {get_common_key(common_key_t::name), convert_u32str_to_str(name)}};

                    if(selected_role == input_role_t::ime)
                    {
                        request[get_common_key(common_key_t::language)] = convert_u32str_to_str(language);
                    }

                    ui_runtime::get_current().get_connection().send(move(request), [this, owner](const json &response)
                    {
                        bool success = response.value(get_response_key(response_key_t::ok), false);
                        ui_runtime::get_current().complete_provider_registration(success);

                        if(!owner.expired())
                        {
                            registering = false;
                            registered = success;

                            if(!registered)
                            {
                                get_current_provider() = nullptr;
                            }
                        }
                    });
                }
                catch(...)
                {
                    registering = false;
                    registered = false;
                    get_current_provider() = nullptr;
                    ui_runtime::get_current().complete_provider_registration(false);
                    throw;
                }
            });
        }
        catch(...)
        {
            registering = false;
            get_current_provider() = nullptr;
            ui_runtime::get_current().complete_provider_registration(false);
            throw;
        }
    }

    void input_provider::process_state(input_ui_state_t &)
    {
    }

    void input_provider::process_input(input_event_t &)
    {
    }

    void input_provider::process_drain()
    {
    }

    void input_provider::begin_input_task()
    {
        REQUIRE(registered && !drain_ack_sent, error_key_t::invalid_input_provider_role);
        input_task_count++;
    }

    void input_provider::finish_input_task()
    {
        REQUIRE(input_task_count > 0u, error_key_t::operation_failed);
        input_task_count--;
        finish_drain();
    }

    void input_provider::finish_drain()
    {
        if(((!draining || drain_ack_sent) || (input_task_count != 0u)) || (pending_send_count != 0u))
        {
            return;
        }

        drain_ack_pending = true;
        drain_ack_sent = true;
        weak_ptr<uint8_t> owner = lifetime;

        ui_runtime::get_current().get_connection().send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_drained)}}, [this, owner](const json &)
        {
            if(!owner.expired())
            {
                drain_ack_pending = false;
            }
        });
    }

    json input_provider::get_wire_event(const input_event_t &event, json wire_event)
    {
        auto original = decode_event_property_container(wire_event);

        for(auto iterator = wire_event.begin();iterator != wire_event.end();)
        {
            if(!event.data.contains(decode_wire_property_name(iterator.key())))
            {
                iterator = wire_event.erase(iterator);
            }
            else
            {
                iterator++;
            }
        }

        for(const auto &[key, value] : event.data.get_item_list())
        {
            if(!original.contains(key) || (original.get_value(key) != value))
            {
                wire_event[encode_wire_property_name(key)] = encode_property_value(value);
            }
        }

        wire_event[get_common_key(common_key_t::event_type)] = event.event_type;
        wire_event[get_common_key(common_key_t::key)] = convert_u32str_to_str(event.key);
        wire_event[get_common_key(common_key_t::text)] = convert_u32str_to_str(event.text);
        wire_event[get_common_key(common_key_t::shift)] = event.shift;
        wire_event[get_common_key(common_key_t::ctrl)] = event.ctrl;
        wire_event[get_common_key(common_key_t::alt)] = event.alt;
        wire_event[get_common_key(common_key_t::meta)] = event.meta;
        return wire_event;
    }

    void input_provider::send_event(const input_event_t &event)
    {
        send_event(get_wire_event(event, json::object()));
    }

    void input_provider::send_event(json event)
    {
        if((!registered || !state.active) || drain_ack_sent)
        {
            return;
        }

        pending_send_count++;
        weak_ptr<uint8_t> owner = lifetime;

        try
        {
            ui_runtime::get_current().get_connection().send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_send)}, {get_request_key(request_key_t::event), move(event)}}, [this, owner](const json &)
            {
                if(!owner.expired())
                {
                    pending_send_count--;
                    finish_drain();
                }
            });
        }
        catch(...)
        {
            pending_send_count--;
            throw;
        }
    }

    void input_provider::commit_text(const u32string &text)
    {
        REQUIRE(role == input_role_t::ime, error_key_t::invalid_input_provider_role);
        send_event(json{{get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::ime_submit)}, {get_common_key(common_key_t::text), convert_u32str_to_str(text)}});
    }

    bool input_provider::dispatch_event(const json &message, event_type_key_t type)
    {
        auto provider = get_current_provider();

        if((provider == nullptr) || (!provider->registered && !provider->registering))
        {
            return false;
        }

        weak_ptr<uint8_t> owner = provider->lifetime;

        if(type == event_type_key_t::input_ui_state)
        {
            input_ui_state_t next;
            next.active = message.value(get_common_key(common_key_t::active), false);
            next.physical = message.value(get_common_key(common_key_t::physical), false);
            auto rectangle = message.find(get_common_key(common_key_t::rectangle));

            if((rectangle != message.end()) && rectangle->is_object())
            {
                next.rectangle = render_rectangle_t{rectangle->at(get_common_key(common_key_t::left)).get<double>(), rectangle->at(get_common_key(common_key_t::top)).get<double>(), rectangle->at(get_common_key(common_key_t::width)).get<double>(), rectangle->at(get_common_key(common_key_t::height)).get<double>()};
            }

            if(message.contains(get_common_key(common_key_t::provider_list)))
            {
                provider->provider_list = decode_input_provider_list(message.at(get_common_key(common_key_t::provider_list)));
            }

            provider->state = move(next);

            if(provider->drain_ack_sent)
            {
                provider->draining = false;
                provider->drain_ack_sent = false;
            }

            provider->process_state(provider->state);

            if(!owner.expired())
            {
                provider->on_state_changed.call_with_lifetime(*provider, owner, provider->state);
            }

            return true;
        }

        if(type == event_type_key_t::input_drain)
        {
            if(!provider->draining)
            {
                provider->draining = true;
                provider->begin_input_task();

                try
                {
                    provider->process_drain();
                }
                catch(...)
                {
                    if(!owner.expired())
                    {
                        provider->finish_input_task();
                    }

                    throw;
                }

                if(!owner.expired())
                {
                    provider->finish_input_task();
                }
            }

            return true;
        }

        if((type != event_type_key_t::key_down) && (type != event_type_key_t::key_up))
        {
            return false;
        }

        if(((provider->role != input_role_t::ime) || !provider->state.active) || provider->draining)
        {
            return true;
        }

        input_event_t event;
        event.event_type = get_event_type_key(type);
        event.key = convert_str_to_u32str(message.value(get_common_key(common_key_t::key), string()));
        event.text = convert_str_to_u32str(message.value(get_common_key(common_key_t::text), string()));
        event.shift = message.value(get_common_key(common_key_t::shift), false);
        event.ctrl = message.value(get_common_key(common_key_t::ctrl), false);
        event.alt = message.value(get_common_key(common_key_t::alt), false);
        event.meta = message.value(get_common_key(common_key_t::meta), false);
        auto wire_event = message;
        wire_event.erase(get_common_key(common_key_t::message_type));
        wire_event.erase(get_common_key(common_key_t::session_id));
        wire_event.erase(get_common_key(common_key_t::session_token));
        event.data = decode_event_property_container(wire_event);
        provider->begin_input_task();

        try
        {
            provider->process_input(event);

            if(owner.expired())
            {
                return true;
            }

            provider->on_input.call_with_lifetime(*provider, owner, event);

            if(owner.expired())
            {
                return true;
            }

            if(!event.handled)
            {
                provider->send_event(get_wire_event(event, move(wire_event)));
            }
        }
        catch(...)
        {
            if(!owner.expired())
            {
                provider->finish_input_task();
            }

            throw;
        }

        if(!owner.expired())
        {
            provider->finish_input_task();
        }

        return true;
    }

    bool input_provider::dispatch_message(const json &message)
    {
        auto provider = get_current_provider();

        if(((provider == nullptr) || (!provider->registered && !provider->registering)) || (parse_message_type_key(message.value(get_common_key(common_key_t::message_type), string())) != message_type_key_t::event))
        {
            return false;
        }

        auto type = parse_event_type_key(message.value(get_common_key(common_key_t::event_type), string()));
        return type.has_value() && dispatch_event(message, *type);
    }

    void input_provider::run()
    {
        weak_ptr<uint8_t> owner = lifetime;

        if(!registered && !registering)
        {
            register_provider(input_role_t::ime);
        }

        while(!owner.expired() && (registered || registering))
        {
            auto &runtime = ui_runtime::get_current();
            runtime.pump_message_list();
            runtime.tick(0.0);
            runtime.flush_window_list();

            if(!owner.expired() && (registered || registering))
            {
                ui_runtime::get_current().wait_for_activity();
            }
        }
    }
}