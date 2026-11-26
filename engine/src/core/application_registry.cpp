#include "application_registry.h"
#include "common/error.h"
#include "common/protocol_key.h"
#include "common/text_encoding.h"
#include "core/service_runtime.h"
#include "driver/process/application_environment.h"
#include "driver/process/process_watch.h"
#include <json.hpp>
#include <cstdint>
#include <exception>
#include <string>
#include <unordered_map>

using namespace std;

bool application_registry::is_local_session(uint64_t session, const process_identity_t &process) const
{
    auto found = session_map.find(session);

    if((((process.id == 0u) || (process.created == 0u)) || (found == session_map.end())) || (found->second.process != process))
    {
        return false;
    }

    try
    {
        process_watch current(process.id);
        return (current.get_creation_time() == process.created) && current.is_alive();
    }
    catch(const exception &)
    {
        return false;
    }
}

bool application_registry::is_protected_process(const process_identity_t &process, const service_runtime &runtime, uint64_t desktop_session) const
{
    if(process.id == get_current_process_id())
    {
        return true;
    }

    for(const auto &[session, record] : session_map)
    {
        if((record.process == process) && ((session == desktop_session) || runtime.provider.get_role(session).has_value()))
        {
            return true;
        }
    }

    return false;
}

application_registry::application_registry() = default;

void application_registry::observe_session(uint64_t session, const process_identity_t &process, const string &name)
{
    REQUIRE((session != 0u) && (!name.empty() && (name.find('\0') == string::npos)), error_key_t::invalid_session);
    convert_str_to_u32str(name);

    if(auto found = session_map.find(session); found != session_map.end())
    {
        REQUIRE((found->second.process == process) && (found->second.name == name), error_key_t::invalid_session);
        return;
    }

    if((process.id != 0u) && (process.created != 0u))
    {
        session_map.insert_or_assign(session, session_record_t{process, name});
    }
}

void application_registry::disconnect_session(uint64_t session)
{
    session_map.erase(session);
}

json application_registry::get_snapshot_list(uint64_t requester, const process_identity_t &process, const service_runtime &runtime)
{
    REQUIRE(is_local_session(requester, process), error_key_t::client_process_verification_failed);
    metric.refresh();
    json result = json::array();

    for(const auto &[session, record] : session_map)
    {
        if(runtime.provider.get_role(session).has_value())
        {
            continue;
        }

        try
        {
            process_watch current(record.process.id);

            if((current.get_creation_time() != record.process.created) || !current.is_alive())
            {
                continue;
            }

            process_metric_t usage = metric.get_metric(record.process);
            result.push_back(json{{get_common_key(common_key_t::session_id), session}, {get_common_key(common_key_t::process_id), record.process.id}, {get_common_key(common_key_t::name), record.name}, {get_common_key(common_key_t::memory_bytes), usage.memory_bytes}, {get_common_key(common_key_t::cpu_percent), usage.cpu_percent}, {get_common_key(common_key_t::gpu_percent), usage.gpu_percent}, {get_common_key(common_key_t::window_list), runtime.get_session_window_list(session)}});
        }
        catch(const exception &)
        {
        }
    }

    return result;
}

bool application_registry::terminate(uint64_t requester, const process_identity_t &process, uint64_t target_session, const service_runtime &runtime, uint64_t desktop_session)
{
    REQUIRE(is_local_session(requester, process), error_key_t::client_process_verification_failed);
    auto found = session_map.find(target_session);

    if((found == session_map.end()) || is_protected_process(found->second.process, runtime, desktop_session))
    {
        return false;
    }

    return metric.terminate(found->second.process);
}

bool application_registry::request_window_close(uint64_t requester, const process_identity_t &process, uint64_t target_session, uint64_t window_id, service_runtime &runtime, uint64_t desktop_session)
{
    REQUIRE(is_local_session(requester, process), error_key_t::client_process_verification_failed);
    auto found = session_map.find(target_session);

    if(((found == session_map.end()) || (target_session == desktop_session)) || runtime.provider.get_role(target_session).has_value())
    {
        return false;
    }

    auto surface = runtime.get_surface_by_id(window_id);

    if((!surface || (surface->session != target_session)) || surface->auxiliary)
    {
        return false;
    }

    if(!is_local_session(target_session, found->second.process))
    {
        return false;
    }

    json message{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::window_close)}, {get_common_key(common_key_t::window), surface->local_id}};

    if(runtime.try_send)
    {
        return runtime.try_send(target_session, message);
    }

    runtime.send(target_session, message);
    return true;
}