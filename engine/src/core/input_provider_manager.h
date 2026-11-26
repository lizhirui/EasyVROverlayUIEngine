#pragma once

#include "common/protocol_key.h"
#include "driver/process/process_watch.h"
#include <json.hpp>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct input_provider_configuration_t
{
    std::u32string name;
    provider_role_key_t role = provider_role_key_t::ime;
    std::filesystem::path executable;
    std::vector<std::u32string> argument_list;
    std::string language = "en";
    bool run_as_administrator = false;
};

class input_provider_manager
{
    private:
        enum class state_t
        {
            stopped,
            starting,
            running
        };

        struct record_t
        {
            uint64_t id = 0u;
            input_provider_configuration_t definition;
            bool configured = false;
            bool failed = false;
            bool owns_process = false;
            state_t state = state_t::stopped;
            uint64_t session = 0u;
            process_identity_t process;
            process_identity_t retiring_process;
            std::function<std::optional<process_identity_t>()> finish_launch;
            std::chrono::steady_clock::time_point deadline;
            std::string error;
        };

        struct selection_t
        {
            uint64_t id = 0u;
            uint64_t owner = 0u;
            bool cancelled = false;
            bool automatic = false;
            std::deque<uint64_t> fallback_list;
        };

        struct ime_selection_t
        {
            uint64_t id = 0u;
            std::u32string name;
            std::string language;
            std::unordered_map<std::string, uint64_t> language_provider_map;
        };

        static constexpr std::chrono::seconds REGISTRATION_TIMEOUT{10};
        uint64_t next_id = 1u;
        bool stopping = false;
        std::unordered_map<uint64_t, record_t> record_map;
        std::vector<uint64_t> record_order;
        std::unordered_map<uint64_t, uint64_t> session_map;
        std::unordered_map<provider_role_key_t, uint64_t> active_map;
        std::unordered_map<provider_role_key_t, std::deque<selection_t>> selection_queue_map;
        std::unordered_set<provider_role_key_t> selecting_role_set;
        std::unordered_map<provider_role_key_t, uint64_t> pending_active_map;
        std::unordered_set<provider_role_key_t> required_role_set;
        std::unordered_set<provider_role_key_t> exhausted_role_set;
        std::string active_language = "en";
        std::unordered_map<std::string, uint64_t> language_provider_map;
        uint64_t selection_owner = 0u;
        std::unordered_map<uint64_t, ime_selection_t> ime_selection_map;
        std::u32string default_ime_name;
        std::string default_ime_language = "en";

        static std::chrono::steady_clock::time_point get_registration_deadline(std::chrono::steady_clock::time_point now);
        void notify_changed();
        bool is_running(const record_t &record) const;
        uint64_t find_ime(const std::u32string &name, const std::string &language, bool running) const;
        uint64_t get_session_ime(uint64_t owner) const;
        void save_ime_selection(uint64_t owner, uint64_t id);
        void remember_ime_selection();
        void commit_active(provider_role_key_t role, uint64_t id);
        void set_active(provider_role_key_t role, uint64_t id);
        uint64_t get_selection_cursor(provider_role_key_t role) const;
        std::vector<uint64_t> get_language_provider_list(const std::string &language) const;
        std::vector<uint64_t> get_recovery_order(provider_role_key_t role) const;
        void process_selection(provider_role_key_t role, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void cancel_automatic_selection(provider_role_key_t role);
        void stop_record(record_t &record);
        void record_failure(record_t &record, const std::string &message);
        bool start_record(record_t &record, std::chrono::steady_clock::time_point now);
        void recover_role(provider_role_key_t role, std::chrono::steady_clock::time_point now);
        bool select_candidate_list(provider_role_key_t role, const std::vector<uint64_t> &candidate_list, std::chrono::steady_clock::time_point now);

    public:
        std::function<process_identity_t(const input_provider_configuration_t &)> launch_process;
        std::function<std::function<std::optional<process_identity_t>()>(const input_provider_configuration_t &)> begin_process_launch;
        std::function<bool(const process_identity_t &)> is_process_alive;
        std::function<void(const process_identity_t &)> stop_process;
        std::function<bool(const process_identity_t &, const std::filesystem::path &)> is_process_matching;
        std::function<void(uint64_t)> close_session;
        std::function<bool(provider_role_key_t, uint64_t, uint64_t)> before_active_changed;
        std::function<void(provider_role_key_t, uint64_t, uint64_t)> on_active_changed;
        std::function<void()> on_changed;
        std::function<void(provider_role_key_t)> on_exhausted;
        std::function<void(const std::u32string &, const std::string &)> on_default_ime_changed;

        input_provider_manager();
        input_provider_manager(const input_provider_manager &) = delete;
        input_provider_manager &operator=(const input_provider_manager &) = delete;
        void configure(const std::vector<input_provider_configuration_t> &configuration_list);
        void start_all(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        bool start_provider(uint64_t id, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        bool select_provider(uint64_t id, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now(), uint64_t owner = 0u);
        bool select_session_provider(uint64_t owner, uint64_t id, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void observe_session(uint64_t owner);
        void set_selection_owner(uint64_t owner);
        void set_default_ime(const std::u32string &name, const std::string &language);
        void verify_default_provider(uint64_t id) const;
        void set_default_provider(uint64_t id);
        bool select_next_provider(provider_role_key_t role, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        bool select_next_language(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void cancel_selection(uint64_t owner, std::optional<provider_role_key_t> role_filter = std::nullopt);
        bool activate_session(provider_role_key_t role, uint64_t session);
        void cancel_activation(provider_role_key_t role, uint64_t session);
        void register_provider(uint64_t session, process_identity_t process, provider_role_key_t role, const std::u32string &name, bool default_provider, const std::string &language = "en", std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        bool is_registration_waiting_for_launch(process_identity_t process) const;
        void disconnect(uint64_t session, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void update(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        void shutdown();
        bool is_active(uint64_t session) const;
        std::optional<provider_role_key_t> get_role(uint64_t session) const;
        uint64_t get_active_session(provider_role_key_t role) const;
        uint64_t get_selected_ime_session(uint64_t owner) const;
        std::vector<uint64_t> get_session_list() const;
        nlohmann::json get_provider_list(uint64_t owner = 0u) const;
};