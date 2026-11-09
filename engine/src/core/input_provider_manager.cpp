#include "input_provider_manager.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "localization/error_language.h"
#include <magic_enum/magic_enum.hpp>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <string>
#include <utility>
#include <vector>
#include <optional>
#include <unordered_map>
#include <unordered_set>

using namespace std;

void input_provider_manager::notify_changed()
{
    if(on_changed)
    {
        on_changed();
    }
}

bool input_provider_manager::is_running(const record_t &record) const
{
    return ((record.state == state_t::running) && (record.session != 0u)) && (((record.process.id == 0u) || !is_process_alive) || is_process_alive(record.process));
}

void input_provider_manager::commit_active(provider_role_key_t role, uint64_t id)
{
    uint64_t previous = active_map.at(role);

    if((id != 0u) || stopping)
    {
        pending_active_map.erase(role);
    }

    auto &queue = selection_queue_map.at(role);

    if((id != 0u) && (!queue.empty() && (queue.front().id == id)))
    {
        queue.pop_front();
    }

    if(previous == id)
    {
        return;
    }

    uint64_t previous_session = (previous == 0u) ? 0u : record_map.at(previous).session;
    active_map.at(role) = id;
    exhausted_role_set.erase(role);

    if((role == provider_role_key_t::ime) && (id != 0u))
    {
        active_language = record_map.at(id).definition.language;
        language_provider_map.insert_or_assign(active_language, id);
    }

    if(on_active_changed)
    {
        on_active_changed(role, previous_session, get_active_session(role));
    }
}

void input_provider_manager::set_active(provider_role_key_t role, uint64_t id)
{
    if(active_map.at(role) == id)
    {
        pending_active_map.erase(role);
        return;
    }

    if(auto pending = pending_active_map.find(role); (pending != pending_active_map.end()) && (pending->second == id))
    {
        return;
    }

    uint64_t previous_session = get_active_session(role);
    uint64_t next_session = (id == 0u) ? 0u : record_map.at(id).session;
    pending_active_map[role] = id;

    if(before_active_changed && !before_active_changed(role, previous_session, next_session))
    {
        return;
    }

    if(auto pending = pending_active_map.find(role); (pending == pending_active_map.end()) || (pending->second != id))
    {
        return;
    }

    const auto &queue = selection_queue_map.at(role);

    if((!queue.empty() && (queue.front().id == id)) && queue.front().cancelled)
    {
        cancel_activation(role, next_session);
        return;
    }

    commit_active(role, id);
}

uint64_t input_provider_manager::get_selection_cursor(provider_role_key_t role) const
{
    uint64_t cursor = active_map.at(role);
    const auto &queue = selection_queue_map.at(role);

    if(auto pending = pending_active_map.find(role); (pending != pending_active_map.end()) && (queue.empty() || !queue.front().cancelled))
    {
        cursor = pending->second;
    }

    for(auto iterator = queue.rbegin();iterator != queue.rend();iterator++)
    {
        if(!iterator->cancelled && record_map.contains(iterator->id))
        {
            return iterator->id;
        }
    }

    return cursor;
}

vector<uint64_t> input_provider_manager::get_language_provider_list(const string &language) const
{
    vector<uint64_t> result;

    if(auto remembered = language_provider_map.find(language); remembered != language_provider_map.end())
    {
        auto found = record_map.find(remembered->second);

        if((found != record_map.end()) && ((found->second.definition.role == provider_role_key_t::ime) && (found->second.definition.language == language)))
        {
            result.push_back(remembered->second);
        }
    }

    for(uint64_t id : record_order)
    {
        const auto &record = record_map.at(id);

        if(((record.definition.role == provider_role_key_t::ime) && (record.definition.language == language)) && (result.empty() || (result.front() != id)))
        {
            result.push_back(id);
        }
    }

    return result;
}

vector<uint64_t> input_provider_manager::get_recovery_order(provider_role_key_t role) const
{
    if(role != provider_role_key_t::ime)
    {
        return record_order;
    }

    auto result = get_language_provider_list(active_language);
    unordered_set<string> language_set{active_language};

    for(uint64_t id : record_order)
    {
        const auto &record = record_map.at(id);

        if((record.definition.role == role) && language_set.insert(record.definition.language).second)
        {
            auto candidate_list = get_language_provider_list(record.definition.language);
            result.insert(result.end(), candidate_list.begin(), candidate_list.end());
        }
    }

    return result;
}

void input_provider_manager::process_selection(provider_role_key_t role, chrono::steady_clock::time_point now)
{
    if(stopping || !selecting_role_set.insert(role).second)
    {
        return;
    }

    try
    {
        auto &queue = selection_queue_map.at(role);

        while((!stopping && !queue.empty()) && !pending_active_map.contains(role))
        {
            auto found = record_map.find(queue.front().id);

            if(queue.front().cancelled)
            {
                queue.pop_front();
                continue;
            }

            if((found != record_map.end()) && (found->second.state == state_t::starting))
            {
                break;
            }

            if((found == record_map.end()) || !is_running(found->second))
            {
                if(queue.front().fallback_list.empty())
                {
                    queue.pop_front();
                    continue;
                }

                uint64_t next = queue.front().fallback_list.front();
                queue.front().fallback_list.pop_front();
                queue.front().id = next;
                auto candidate = record_map.find(next);

                if((candidate != record_map.end()) && ((candidate->second.state == state_t::stopped) && candidate->second.configured))
                {
                    start_record(candidate->second, now);
                }

                continue;
            }

            const auto &record = found->second;

            if(active_map.at(role) == record.id)
            {
                queue.pop_front();
                continue;
            }

            set_active(role, record.id);
        }
    }
    catch(...)
    {
        selecting_role_set.erase(role);
        throw;
    }

    selecting_role_set.erase(role);
}

void input_provider_manager::cancel_automatic_selection(provider_role_key_t role)
{
    auto &queue = selection_queue_map.at(role);
    auto pending = pending_active_map.find(role);

    for(auto iterator = queue.begin();iterator != queue.end();)
    {
        if(!iterator->automatic)
        {
            iterator++;
        }
        else if(((iterator == queue.begin()) && (pending != pending_active_map.end())) && (pending->second == iterator->id))
        {
            iterator->cancelled = true;
            iterator++;
        }
        else
        {
            iterator = queue.erase(iterator);
        }
    }
}

void input_provider_manager::stop_record(record_t &record)
{
    if(((record.owns_process && (record.process.id != 0u)) && (record.process.created != 0u)) && stop_process)
    {
        stop_process(record.process);
    }

    record.process = {};
    record.owns_process = false;
    record.state = state_t::stopped;
}

void input_provider_manager::record_failure(record_t &record, const string &message)
{
    stop_record(record);
    record.failed = true;
    record.error = message;

    if(auto remembered = language_provider_map.find(record.definition.language); (record.definition.role == provider_role_key_t::ime) && ((remembered != language_provider_map.end()) && (remembered->second == record.id)))
    {
        language_provider_map.erase(remembered);
    }

    if(auto pending = pending_active_map.find(record.definition.role); (pending != pending_active_map.end()) && (pending->second == record.id))
    {
        pending_active_map.erase(pending);
    }
}

bool input_provider_manager::start_record(record_t &record, chrono::steady_clock::time_point now)
{
    if(record.state != state_t::stopped)
    {
        return true;
    }

    REQUIRE(record.configured, error_key_t::unknown_object);
    record.failed = false;
    record.error.clear();

    try
    {
        REQUIRE(static_cast<bool>(launch_process), error_key_t::input_provider_start_failed, convert_u32str_to_str(record.definition.name));
        record.process = launch_process(record.definition);
        REQUIRE((record.process.id != 0u) && (record.process.created != 0u), error_key_t::input_provider_start_failed, convert_u32str_to_str(record.definition.name));
        record.owns_process = true;
        record.state = state_t::starting;
        record.deadline = now + REGISTRATION_TIMEOUT;
        return true;
    }
    catch(const exception &error)
    {
        record_failure(record, get_localized_error_message(error));
        return false;
    }
}

void input_provider_manager::recover_role(provider_role_key_t role, chrono::steady_clock::time_point now)
{
    process_selection(role, now);

    if((stopping || (active_map.at(role) != 0u)) || !selection_queue_map.at(role).empty())
    {
        return;
    }

    if(auto pending = pending_active_map.find(role); pending != pending_active_map.end())
    {
        auto found = record_map.find(pending->second);

        if((found != record_map.end()) && is_running(found->second))
        {
            return;
        }

        pending_active_map.erase(pending);
    }

    auto order = get_recovery_order(role);

    for(uint64_t id : order)
    {
        auto &record = record_map.at(id);

        if((record.definition.role == role) && is_running(record))
        {
            set_active(role, id);
            return;
        }
    }

    for(uint64_t id : order)
    {
        const auto &record = record_map.at(id);

        if((record.definition.role == role) && (record.state == state_t::starting))
        {
            return;
        }
    }

    for(uint64_t id : order)
    {
        auto &record = record_map.at(id);

        if(((record.definition.role == role) && record.configured) && !record.failed)
        {
            if(start_record(record, now))
            {
                return;
            }
        }
    }

    if((required_role_set.contains(role) && exhausted_role_set.insert(role).second) && on_exhausted)
    {
        on_exhausted(role);
    }
}

bool input_provider_manager::select_candidate_list(provider_role_key_t role, const vector<uint64_t> &candidate_list, chrono::steady_clock::time_point now)
{
    for(size_t index = 0u;index < candidate_list.size();index++)
    {
        auto found = record_map.find(candidate_list[index]);

        if(found == record_map.end())
        {
            continue;
        }

        auto &record = found->second;

        if((record.definition.role != role) || ((record.state == state_t::stopped) && !record.configured))
        {
            continue;
        }

        bool started = (record.state == state_t::running) ? is_running(record) : start_record(record, now);

        if(!started)
        {
            continue;
        }

        selection_t selection{record.id, 0u, false, false};

        for(size_t remaining = index + size_t{1u};remaining < candidate_list.size();remaining++)
        {
            selection.fallback_list.push_back(candidate_list[remaining]);
        }

        selection_queue_map.at(role).push_back(move(selection));
        exhausted_role_set.erase(role);
        recover_role(role, now);
        notify_changed();
        return true;
    }

    recover_role(role, now);
    notify_changed();
    return false;
}

input_provider_manager::input_provider_manager()
{
    active_map.emplace(provider_role_key_t::layout, 0u);
    active_map.emplace(provider_role_key_t::ime, 0u);
    selection_queue_map.emplace(provider_role_key_t::layout, deque<selection_t>{});
    selection_queue_map.emplace(provider_role_key_t::ime, deque<selection_t>{});
}

void input_provider_manager::configure(const vector<input_provider_configuration_t> &configuration_list)
{
    REQUIRE(record_map.empty(), error_key_t::input_provider_configuration_invalid, string{});
    unordered_map<provider_role_key_t, unordered_map<string, unordered_set<u32string>>> name_map;

    for(const auto &definition : configuration_list)
    {
        REQUIRE((definition.role == provider_role_key_t::layout) || (definition.role == provider_role_key_t::ime), error_key_t::invalid_input_provider_role);
        REQUIRE(!definition.name.empty() && !definition.executable.empty(), error_key_t::input_provider_configuration_invalid, convert_u32str_to_str(definition.name));
        REQUIRE((definition.role != provider_role_key_t::ime) || !definition.language.empty(), error_key_t::input_provider_configuration_invalid, convert_u32str_to_str(definition.name));

        if(definition.role == provider_role_key_t::ime)
        {
            convert_str_to_u32str(definition.language);
        }

        auto &language_name_set = name_map[definition.role][(definition.role == provider_role_key_t::ime) ? definition.language : string{}];
        REQUIRE(language_name_set.insert(definition.name).second, error_key_t::input_provider_configuration_invalid, convert_u32str_to_str(definition.name));
    }

    for(const auto &definition : configuration_list)
    {
        record_t record;
        record.id = next_id++;
        record.definition = definition;
        record.configured = true;
        record_order.push_back(record.id);
        record_map.emplace(record.id, move(record));
        required_role_set.insert(definition.role);
    }

    notify_changed();
}

void input_provider_manager::start_all(chrono::steady_clock::time_point now)
{
    if(stopping)
    {
        return;
    }

    for(uint64_t id : record_order)
    {
        auto &record = record_map.at(id);

        if(record.configured && !record.failed)
        {
            start_record(record, now);
        }
    }

    recover_role(provider_role_key_t::layout, now);
    recover_role(provider_role_key_t::ime, now);
    notify_changed();
}

bool input_provider_manager::start_provider(uint64_t id, chrono::steady_clock::time_point now)
{
    REQUIRE(!stopping, error_key_t::service_stopped);
    auto found = record_map.find(id);
    REQUIRE(found != record_map.end(), error_key_t::unknown_object);
    bool started = start_record(found->second, now);

    if(started)
    {
        exhausted_role_set.erase(found->second.definition.role);
    }

    recover_role(found->second.definition.role, now);
    notify_changed();
    return started;
}

bool input_provider_manager::select_provider(uint64_t id, chrono::steady_clock::time_point now, uint64_t owner)
{
    REQUIRE(!stopping, error_key_t::service_stopped);
    auto found = record_map.find(id);
    REQUIRE(found != record_map.end(), error_key_t::unknown_object);
    auto &record = found->second;
    provider_role_key_t role = record.definition.role;
    bool started = (record.state == state_t::running) ? is_running(record) : start_record(record, now);

    if(started)
    {
        if(active_map.at(role) == id)
        {
            cancel_automatic_selection(role);
        }

        selection_queue_map.at(role).push_back(selection_t{id, owner, false, false});
        exhausted_role_set.erase(role);
    }

    recover_role(role, now);
    notify_changed();
    return started;
}

bool input_provider_manager::select_next_provider(provider_role_key_t role, chrono::steady_clock::time_point now)
{
    if(stopping || !active_map.contains(role))
    {
        return false;
    }

    uint64_t cursor = get_selection_cursor(role);
    string language = active_language;

    if((role == provider_role_key_t::ime) && record_map.contains(cursor))
    {
        language = record_map.at(cursor).definition.language;
    }

    auto order = record_order;

    if(order.empty())
    {
        return false;
    }

    auto current = ranges::find(order, cursor);
    size_t index = (current == order.end()) ? 0u : (static_cast<size_t>(current - order.begin()) + size_t{1u});
    vector<uint64_t> candidate_list;

    for(size_t count = 0u;count < order.size();count++)
    {
        if(index == order.size())
        {
            index = 0u;
        }

        uint64_t id = order[index++];
        const auto &record = record_map.at(id);

        if(((id == cursor) || (record.definition.role != role)) || ((role == provider_role_key_t::ime) && (record.definition.language != language)))
        {
            continue;
        }

        candidate_list.push_back(id);
    }

    return select_candidate_list(role, candidate_list, now);
}

bool input_provider_manager::select_next_language(chrono::steady_clock::time_point now)
{
    if(stopping)
    {
        return false;
    }

    uint64_t cursor = get_selection_cursor(provider_role_key_t::ime);
    string language = record_map.contains(cursor) ? record_map.at(cursor).definition.language : active_language;
    vector<string> language_list;
    unordered_set<string> language_set;

    for(uint64_t id : record_order)
    {
        const auto &record = record_map.at(id);

        if((record.definition.role == provider_role_key_t::ime) && language_set.insert(record.definition.language).second)
        {
            language_list.push_back(record.definition.language);
        }
    }

    if(language_list.empty())
    {
        return false;
    }

    auto current = ranges::find(language_list, language);
    size_t index = (current == language_list.end()) ? 0u : (static_cast<size_t>(current - language_list.begin()) + size_t{1u});
    vector<uint64_t> candidate_list;

    for(size_t count = 0u;count < language_list.size();count++)
    {
        if(index == language_list.size())
        {
            index = 0u;
        }

        const auto &next = language_list[index++];

        if(next == language)
        {
            continue;
        }

        auto group = get_language_provider_list(next);
        candidate_list.insert(candidate_list.end(), group.begin(), group.end());
    }

    return select_candidate_list(provider_role_key_t::ime, candidate_list, now);
}

void input_provider_manager::cancel_selection(uint64_t owner)
{
    if(stopping || (owner == 0u))
    {
        return;
    }

    bool changed = false;

    for(auto &[role, queue] : selection_queue_map)
    {
        auto pending = pending_active_map.find(role);

        for(auto iterator = queue.begin();iterator != queue.end();)
        {
            if(iterator->owner != owner)
            {
                iterator++;
            }
            else if(((iterator == queue.begin()) && (pending != pending_active_map.end())) && (pending->second == iterator->id))
            {
                changed = true;
                iterator->cancelled = true;
                iterator++;
            }
            else
            {
                changed = true;
                iterator = queue.erase(iterator);
            }
        }

        process_selection(role);
    }

    if(changed)
    {
        notify_changed();
    }
}

bool input_provider_manager::activate_session(provider_role_key_t role, uint64_t session)
{
    if(stopping || !active_map.contains(role))
    {
        return false;
    }

    uint64_t id = 0u;

    if(session != 0u)
    {
        auto found = session_map.find(session);

        if(found == session_map.end())
        {
            return false;
        }

        const auto &record = record_map.at(found->second);

        if((record.definition.role != role) || !is_running(record))
        {
            return false;
        }

        id = record.id;
    }

    if(auto pending = pending_active_map.find(role); (pending != pending_active_map.end()) ? (pending->second != id) : (active_map.at(role) != id))
    {
        return false;
    }

    if(active_map.at(role) == id)
    {
        return true;
    }

    const auto &queue = selection_queue_map.at(role);

    if((!queue.empty() && (queue.front().id == id)) && queue.front().cancelled)
    {
        cancel_activation(role, session);
        return false;
    }

    commit_active(role, id);
    notify_changed();
    process_selection(role);
    return true;
}

void input_provider_manager::cancel_activation(provider_role_key_t role, uint64_t session)
{
    auto pending = pending_active_map.find(role);

    if(pending == pending_active_map.end())
    {
        return;
    }

    auto found = record_map.find(pending->second);

    if((found == record_map.end()) || (found->second.session != session))
    {
        return;
    }

    auto &queue = selection_queue_map.at(role);

    if(!queue.empty() && (queue.front().id == pending->second))
    {
        queue.pop_front();
    }

    pending_active_map.erase(pending);
    process_selection(role);
    notify_changed();
}

void input_provider_manager::register_provider(uint64_t session, process_identity_t process, provider_role_key_t role, const u32string &name, bool default_provider, const string &language)
{
    REQUIRE(!stopping, error_key_t::service_stopped);
    REQUIRE(session != 0u, error_key_t::invalid_session);
    REQUIRE((role == provider_role_key_t::layout) || (role == provider_role_key_t::ime), error_key_t::invalid_input_provider_role);
    REQUIRE((role != provider_role_key_t::ime) || !language.empty(), error_key_t::input_provider_configuration_invalid, convert_u32str_to_str(name));

    if(role == provider_role_key_t::ime)
    {
        convert_str_to_u32str(language);
    }

    REQUIRE((process.id == 0u) == (process.created == 0u), error_key_t::invalid_session);
    REQUIRE(((process.id == 0u) || !is_process_alive) || is_process_alive(process), error_key_t::invalid_session);

    if(auto existing = session_map.find(session); existing != session_map.end())
    {
        REQUIRE(record_map.at(existing->second).definition.role == role, error_key_t::invalid_input_provider_role);
        REQUIRE((role != provider_role_key_t::ime) || (record_map.at(existing->second).definition.language == language), error_key_t::invalid_input_provider_role);
        REQUIRE(record_map.at(existing->second).process == process, error_key_t::invalid_session);
        return;
    }

    for(const auto &[candidate_id, candidate] : record_map)
    {
        if((candidate.configured && (candidate.process == process)) && (process.id != 0u))
        {
            REQUIRE(candidate.definition.role == role, error_key_t::invalid_input_provider_role);
            REQUIRE(candidate.session == 0u, error_key_t::invalid_session);
        }
    }

    uint64_t id = 0u;

    for(uint64_t candidate_id : record_order)
    {
        auto &candidate = record_map.at(candidate_id);

        if((!candidate.configured || (candidate.definition.role != role)) || (candidate.state == state_t::running))
        {
            continue;
        }

        bool launched = ((candidate.state == state_t::starting) && (candidate.process == process)) && (process.id != 0u);
        bool external = (((candidate.state == state_t::stopped) && (candidate.definition.name == name)) && ((role != provider_role_key_t::ime) || (candidate.definition.language == language))) && (((process.id != 0u) && is_process_matching) && is_process_matching(process, candidate.definition.executable));

        if(launched || external)
        {
            REQUIRE((role != provider_role_key_t::ime) || (candidate.definition.language == language), error_key_t::invalid_input_provider_role);
            id = candidate_id;
            break;
        }
    }

    if(id == 0u)
    {
        record_t record;
        record.id = next_id++;
        record.definition.role = role;
        record.definition.language = language;
        record.definition.name = name.empty() ? ((convert_str_to_u32str(string(get_provider_role_key(role))) + U"_") + convert_str_to_u32str(to_string(session))) : name;
        id = record.id;
        record_order.push_back(id);
        record_map.emplace(id, move(record));
    }

    auto &record = record_map.at(id);
    record.session = session;
    record.process = process;
    record.state = state_t::running;
    record.failed = false;
    record.error.clear();
    session_map.emplace(session, id);
    required_role_set.insert(role);
    exhausted_role_set.erase(role);
    auto &queue = selection_queue_map.at(role);

    bool requested = ranges::any_of(queue, [id](const selection_t &selection)
    {
        return selection.id == id;
    });

    if(!requested && (!default_provider || (((active_map.at(role) == 0u) && !pending_active_map.contains(role)) && queue.empty())))
    {
        queue.push_back(selection_t{id, session, false, true});
    }

    process_selection(role);
    notify_changed();
}

void input_provider_manager::disconnect(uint64_t session, chrono::steady_clock::time_point now)
{
    cancel_selection(session);
    auto found = session_map.find(session);

    if(found == session_map.end())
    {
        return;
    }

    uint64_t id = found->second;
    auto &record = record_map.at(id);
    provider_role_key_t role = record.definition.role;

    if(active_map.at(role) == id)
    {
        commit_active(role, 0u);
    }

    session_map.erase(found);
    record.session = 0u;
    record_failure(record, get_localized_error_message(engine_error(error_key_t::input_provider_disconnected, vector<string>{convert_u32str_to_str(record.definition.name)})));

    if(!record.configured)
    {
        record_map.erase(id);
        erase(record_order, id);
    }

    recover_role(role, now);
    notify_changed();
}

void input_provider_manager::update(chrono::steady_clock::time_point now)
{
    if(stopping)
    {
        return;
    }

    auto order = record_order;
    bool changed = false;

    for(uint64_t id : order)
    {
        auto found = record_map.find(id);

        if(found == record_map.end())
        {
            continue;
        }

        auto &record = found->second;
        bool dead = ((record.process.id != 0u) && is_process_alive) && !is_process_alive(record.process);

        if((record.state == state_t::running) && dead)
        {
            uint64_t session = record.session;
            disconnect(session, now);

            if(close_session)
            {
                close_session(session);
            }
        }
        else if((record.state == state_t::starting) && (dead || (now >= record.deadline)))
        {
            record_failure(record, get_localized_error_message(engine_error(error_key_t::input_provider_registration_timeout, vector<string>{convert_u32str_to_str(record.definition.name)})));
            changed = true;
        }
    }

    recover_role(provider_role_key_t::layout, now);
    recover_role(provider_role_key_t::ime, now);

    if(changed)
    {
        notify_changed();
    }
}

void input_provider_manager::shutdown()
{
    if(stopping)
    {
        return;
    }

    stopping = true;
    commit_active(provider_role_key_t::layout, 0u);
    commit_active(provider_role_key_t::ime, 0u);

    for(auto &[id, record] : record_map)
    {
        stop_record(record);
        record.session = 0u;
    }

    session_map.clear();

    for(auto &[role, queue] : selection_queue_map)
    {
        queue.clear();
    }

    pending_active_map.clear();
    language_provider_map.clear();

    erase_if(record_order, [this](uint64_t id)
    {
        return !record_map.at(id).configured;
    });

    erase_if(record_map, [](const auto &item)
    {
        return !item.second.configured;
    });

    notify_changed();
}

optional<provider_role_key_t> input_provider_manager::get_role(uint64_t session) const
{
    auto found = session_map.find(session);

    if(found == session_map.end())
    {
        return {};
    }

    return record_map.at(found->second).definition.role;
}

uint64_t input_provider_manager::get_active_session(provider_role_key_t role) const
{
    uint64_t id = active_map.at(role);
    return (id == 0u) ? 0u : record_map.at(id).session;
}

bool input_provider_manager::is_active(uint64_t session) const
{
    return (session != 0u) && ((session == get_active_session(provider_role_key_t::layout)) || (session == get_active_session(provider_role_key_t::ime)));
}

vector<uint64_t> input_provider_manager::get_session_list() const
{
    vector<uint64_t> result;
    result.reserve(session_map.size());

    for(const auto &[session, id] : session_map)
    {
        result.push_back(session);
    }

    return result;
}

nlohmann::json input_provider_manager::get_provider_list() const
{
    nlohmann::json result = nlohmann::json::array();

    for(uint64_t id : record_order)
    {
        const auto &record = record_map.at(id);
        result.push_back({{get_common_key(common_key_t::id), id}, {get_common_key(common_key_t::name), convert_u32str_to_str(record.definition.name)}, {get_request_key(request_key_t::role), get_provider_role_key(record.definition.role)}, {get_common_key(common_key_t::state), string(magic_enum::enum_name(record.state))}, {get_common_key(common_key_t::configured), record.configured}, {get_common_key(common_key_t::active), active_map.at(record.definition.role) == id}, {get_common_key(common_key_t::process_id), record.process.id}, {get_response_key(response_key_t::error), record.error}});

        if(record.definition.role == provider_role_key_t::ime)
        {
            result.back()[get_common_key(common_key_t::language)] = record.definition.language;
        }
    }

    return result;
}