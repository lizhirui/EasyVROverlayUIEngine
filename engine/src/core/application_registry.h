#pragma once

#include "driver/process/process_metric.h"
#include "driver/process/process_watch.h"
#include <json.hpp>
#include <cstdint>
#include <string>
#include <unordered_map>

class service_runtime;

class application_registry
{
    private:
        struct session_record_t
        {
            process_identity_t process;
            std::string name;
        };

        process_metric metric;
        std::unordered_map<uint64_t, session_record_t> session_map;

        bool is_local_session(uint64_t session, const process_identity_t &process) const;
        bool is_protected_process(const process_identity_t &process, const service_runtime &runtime, uint64_t desktop_session) const;

    public:
        application_registry();
        application_registry(const application_registry &) = delete;
        application_registry &operator=(const application_registry &) = delete;
        void observe_session(uint64_t session, const process_identity_t &process, const std::string &name);
        void disconnect_session(uint64_t session);
        nlohmann::json get_snapshot_list(uint64_t requester, const process_identity_t &process, const service_runtime &runtime);
        bool terminate(uint64_t requester, const process_identity_t &process, uint64_t target_session, const service_runtime &runtime, uint64_t desktop_session);
        bool request_window_close(uint64_t requester, const process_identity_t &process, uint64_t target_session, uint64_t window_id, service_runtime &runtime, uint64_t desktop_session);
};