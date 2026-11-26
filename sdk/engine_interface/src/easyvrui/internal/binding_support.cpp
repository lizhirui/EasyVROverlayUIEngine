#include "binding_support.h"
#include "easyvrui/application.h"
#include "easyvrui/serialization/wire_value.h"
#include "input/input_provider_wire.h"
#include "easyvrui/internal/value_support.h"
#include "easyvrui/client/connection.h"
#include "easyvrui/control/control.h"
#include "easyvrui/control/control_base.h"
#include "easyvrui/control/window.h"
#include "easyvrui/core/ui_runtime.h"
#include "easyvrui/internal/control_access.h"
#include "easyvrui/input/input_provider.h"
#include "easyvrui/engine_configuration.h"
#include "easyvrui/render/command_renderer.h"
#include "easyvrui/serialization/protocol_key.h"
#include "driver/process/application_environment.h"
#include "driver/text/text_engine.h"
#include <cstdint>
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    text_engine &binding_support::get_text_engine()
    {
        thread_local text_engine engine;
        return engine;
    }

    void binding_support::process_input(control_base &source, control_input_event_args_t &event)
    {
        control_access::process_input(source, event);
    }

    std::weak_ptr<uint8_t> binding_support::get_control_dispatch_token(const control_base &source)
    {
        return control_access::get_dispatch_token(source);
    }

    int32_t binding_support::visit_owned_control(const control_base &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context)
    {
        return control_access::visit_owned_control(source, visit, context);
    }

    int32_t binding_support::visit_owned_control(const control_collection &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context)
    {
        return control_access::visit_owned_control(source, visit, context);
    }

    rectangle_t binding_support::get_input_rectangle(const control &source)
    {
        return control_access::get_input_rectangle(source);
    }

    double binding_support::get_content_top(const control &source)
    {
        return control_access::get_content_top(source);
    }

    void binding_support::run_application(const std::u32string &name, const std::function<void()> &process_signal)
    {
        auto &runtime = ui_runtime::get_current();
        runtime.set_session_name(name);

        if(!runtime.get_has_window())
        {
            return;
        }

        try
        {
            for(;;)
            {
                while(runtime.get_has_window() && !runtime.stopped)
                {
                    if(process_signal)
                    {
                        process_signal();
                    }

                    pump();

                    if(runtime.get_has_window() && !runtime.stopped)
                    {
                        runtime.wait_for_activity();
                    }
                }

                runtime.finish_run();

                if(!runtime.get_has_window() || runtime.stopped)
                {
                    return;
                }
            }
        }
        catch(...)
        {
            auto failure = std::current_exception();

            try
            {
                runtime.finish_run();
            }
            catch(...)
            {
            }

            runtime.get_connection().close();
            std::rethrow_exception(failure);
        }
    }

    void binding_support::pump_message_list()
    {
        ui_runtime::get_current().pump_message_list();
    }

    void binding_support::run_input_provider(input_provider &provider, const std::function<void()> &process_signal)
    {
        provider.run_with_signal(process_signal);
    }

    event_container<controller_event_args_t> &binding_support::get_controller_input_event(control_base &source)
    {
        return control_access::get_controller_input_event(source);
    }

    bool binding_support::dispatch_input_message(const json &message)
    {
        return input_provider::wire::dispatch_message(message);
    }

    void binding_support::send_input_event(input_provider &provider, json event)
    {
        input_provider::wire::send_event(provider, std::move(event));
    }

    void binding_support::shutdown_application()
    {
        auto &runtime = ui_runtime::get_current();

        try
        {
            runtime.shutdown();
        }
        catch(...)
        {
        }

        runtime.get_connection().close();
    }

    json binding_support::record_window(const window &source)
    {
        command_renderer renderer(ui_runtime::get_current(), source, false);
        json result = json::array();

        for(const auto &node : renderer.get_node_list())
        {
            result.push_back(json{{"node", node.id}, {"command_list", node.command_list}});
        }

        return result;
    }

    std::string binding_support::encode_present_json(json window_list, uint64_t session_id, const std::string &token, uint64_t id)
    {
        return encode_json(json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::request)}, {get_common_key(common_key_t::id), id}, {get_request_key(request_key_t::op), get_operation_key(operation_key_t::present)}, {get_common_key(common_key_t::session_id), session_id}, {get_common_key(common_key_t::session_token), token}, {get_request_key(request_key_t::window_list), std::move(window_list)}});
    }

    double binding_support::measure_text(const std::u32string &text, const font_t &font)
    {
        return get_text_engine().measure(text, font.family, font.size, font.bold, font.italic);
    }

    uint64_t binding_support::get_text_index(const std::u32string &text, const font_t &font, double position)
    {
        return get_text_engine().get_text_index(text, font.family, font.size, font.bold, font.italic, position);
    }

    std::vector<uint64_t> binding_support::get_grapheme_boundary_list(const std::u32string &text)
    {
        return get_text_engine().get_grapheme_boundary_list(text);
    }

    vec3_t binding_support::get_laser_position_offset()
    {
        return engine_configuration::get_current().get_laser_position_offset();
    }

    void binding_support::set_laser_position_offset(const vec3_t &value)
    {
        engine_configuration::get_current().set_laser_position_offset(value);
    }

    vec3_t binding_support::get_laser_rotation_offset()
    {
        return engine_configuration::get_current().get_laser_rotation_offset();
    }

    void binding_support::set_laser_rotation_offset(const vec3_t &value)
    {
        engine_configuration::get_current().set_laser_rotation_offset(value);
    }

    bool binding_support::reset_body_center()
    {
        return engine_configuration::get_current().reset_body_center();
    }

    std::vector<provider_info_t> binding_support::get_input_provider_list()
    {
        return engine_configuration::get_current().get_input_provider_list();
    }

    bool binding_support::start_input_provider(uint64_t id)
    {
        return engine_configuration::get_current().start_input_provider(id);
    }

    void binding_support::select_input_provider(uint64_t id, std::function<void(const json &)> completion, bool default_provider)
    {
        engine_configuration::get_current().select_input_provider(id, std::move(completion), default_provider);
    }
}