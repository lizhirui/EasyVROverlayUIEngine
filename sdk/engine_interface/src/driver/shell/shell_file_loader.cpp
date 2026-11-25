#include "shell_file_loader.h"
#include "easyvrui/common/require.h"
#include "easyvrui/common/error.h"
#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

using namespace std;

namespace easyvrui
{
    class shell_file_loader::implementation : public enable_shared_from_this<implementation>
    {
        private:
            static constexpr size_t MAXIMUM_PENDING_BATCH_COUNT = 2u;
            static constexpr size_t FIRST_DETAIL_BATCH_COUNT = 16u;
            static constexpr size_t DETAIL_BATCH_COUNT = 64u;
            static constexpr uint32_t ICON_SIZE = 36u;

            struct request_t
            {
                uint64_t generation = 0u;
                filesystem::path directory;
                shared_ptr<const vector<shell_file_entry_t>> entry_list;
                size_t offset = 0u;
                bool skipped = false;
            };

            shared_ptr<uint8_t> callback_lifetime = make_shared<uint8_t>(uint8_t{});
            mutex gate;
            condition_variable ready;
            bool stopping = false;
            bool delivery_pending = false;
            uint64_t delivery_ticket = 0u;
            uint64_t entry_generation = 0u;
            uint64_t place_generation = 0u;
            optional<request_t> directory_request;
            optional<request_t> entry_request;
            optional<request_t> place_request;
            deque<shell_file_batch_t> batch_queue;
            dispatcher_t dispatcher;
            receiver_t receiver;
            shell_file_provider_t provider;
            shell_management management;

            bool get_is_current(const shell_file_batch_t &batch) const
            {
                bool place = ((batch.type == shell_file_batch_type_t::place_base) || (batch.type == shell_file_batch_type_t::place_detail)) || (batch.type == shell_file_batch_type_t::place_failed);
                return !stopping && (batch.generation == (place ? place_generation : entry_generation));
            }

            bool get_is_canceled(uint64_t generation)
            {
                lock_guard lock(gate);
                return stopping || (generation != entry_generation);
            }

            vector<shell_file_entry_t> read_directory(const filesystem::path &directory, const function<bool()> &canceled)
            {
                if(provider.read_directory)
                {
                    return provider.read_directory(directory, canceled);
                }

                vector<shell_file_entry_t> result;

                if(shell_management::is_server_root(directory))
                {
                    for(auto &path : shell_management::get_server_share_list(directory, canceled))
                    {
                        shell_file_entry_t entry;
                        entry.path = move(path);
                        entry.directory = true;
                        result.push_back(move(entry));
                    }

                    return result;
                }

                auto visibility = management.get_visibility_setting();
                error_code error;
                filesystem::directory_iterator iterator(directory, filesystem::directory_options::none, error);

                while(!error && (iterator != filesystem::directory_iterator{}))
                {
                    if(canceled())
                    {
                        return {};
                    }

                    error_code entry_error;
                    bool directory_entry = iterator->is_directory(entry_error);

                    if(!entry_error && management.is_path_visible(iterator->path(), visibility))
                    {
                        shell_file_entry_t entry;
                        entry.path = iterator->path();
                        entry.directory = directory_entry;
                        result.push_back(move(entry));
                    }

                    iterator.increment(error);
                }

                REQUIRE(!error, error_key_t::operation_failed, error.message());
                return result;
            }

            vector<shell_file_entry_t> read_place()
            {
                if(provider.read_place)
                {
                    return provider.read_place();
                }

                vector<shell_file_entry_t> result;

                for(const auto &path : management.get_place_path_list())
                {
                    shell_file_entry_t entry;
                    entry.path = path;
                    entry.directory = true;
                    result.push_back(move(entry));
                }

                return result;
            }

            shell_file_entry_t read_detail(const shell_file_entry_t &entry)
            {
                if(provider.read_detail)
                {
                    return provider.read_detail(entry);
                }

                shell_file_entry_t result = entry;
                result.information = management.get_item_info(entry.path, ICON_SIZE, entry.directory);

                if(entry.place)
                {
                    return result;
                }

                error_code error;
                auto write_time = filesystem::last_write_time(entry.path, error);

                if(!error)
                {
                    result.modified_text = management.get_modified_text(write_time);
                }

                if(!entry.directory)
                {
                    error.clear();
                    uintmax_t size = filesystem::file_size(entry.path, error);

                    if(!error)
                    {
                        result.size_text = management.get_size_text(size);
                    }
                }

                return result;
            }

            void schedule_delivery(uint64_t ticket)
            {
                weak_ptr<implementation> owner = shared_from_this();

                dispatcher([owner, ticket]()
                {
                    if(auto retained = owner.lock())
                    {
                        retained->deliver_batch(ticket);
                    }
                });
            }

            void finish_delivery(uint64_t ticket)
            {
                bool pending = false;
                {
                    lock_guard lock(gate);

                    if(stopping || (ticket != delivery_ticket))
                    {
                        return;
                    }

                    pending = !batch_queue.empty();
                    delivery_pending = pending;
                }

                if(pending)
                {
                    schedule_delivery(ticket);
                }
            }

            void deliver_batch(uint64_t ticket)
            {
                shell_file_batch_t batch;
                receiver_t callback;
                {
                    lock_guard lock(gate);

                    if(stopping || (ticket != delivery_ticket))
                    {
                        return;
                    }

                    if(batch_queue.empty())
                    {
                        delivery_pending = false;
                        return;
                    }

                    batch = move(batch_queue.front());
                    batch_queue.pop_front();

                    if(get_is_current(batch))
                    {
                        callback = receiver;
                    }
                }

                ready.notify_all();

                try
                {
                    if(callback)
                    {
                        callback(batch);
                    }
                }
                catch(...)
                {
                    finish_delivery(ticket);
                    throw;
                }

                finish_delivery(ticket);
            }

            bool publish_batch(shell_file_batch_t batch)
            {
                bool schedule = false;
                uint64_t ticket = 0u;
                {
                    unique_lock lock(gate);

                    ready.wait(lock, [&]()
                    {
                        return !get_is_current(batch) || (batch_queue.size() < MAXIMUM_PENDING_BATCH_COUNT);
                    });

                    if(!get_is_current(batch))
                    {
                        return false;
                    }

                    batch_queue.push_back(move(batch));
                    schedule = !delivery_pending;
                    delivery_pending = true;
                    ticket = delivery_ticket;
                }

                if(schedule)
                {
                    schedule_delivery(ticket);
                }

                return true;
            }

            void run_directory_worker()
            {
                while(true)
                {
                    request_t request;
                    {
                        unique_lock lock(gate);

                        ready.wait(lock, [&]()
                        {
                            return stopping || directory_request.has_value();
                        });

                        if(stopping)
                        {
                            return;
                        }

                        request = move(*directory_request);
                        directory_request.reset();
                    }

                    try
                    {
                        auto entry_list = read_directory(request.directory, [this, generation = request.generation]()
                        {
                            return get_is_canceled(generation);
                        });

                        if(get_is_canceled(request.generation))
                        {
                            continue;
                        }

                        sort(entry_list.begin(), entry_list.end(), [](const shell_file_entry_t &first, const shell_file_entry_t &second)
                        {
                            return (first.directory != second.directory) ? first.directory : (first.path.filename().native() < second.path.filename().native());
                        });

                        for(size_t index = 0u;index < entry_list.size();index++)
                        {
                            entry_list[index].index = index;
                        }

                        request.entry_list = make_shared<const vector<shell_file_entry_t>>(move(entry_list));

                        if(publish_batch({shell_file_batch_type_t::entry_base, request.generation, request.directory, request.entry_list, false, false}))
                        {
                            lock_guard lock(gate);

                            if(!stopping && (request.generation == entry_generation))
                            {
                                entry_request = move(request);
                            }
                        }

                        ready.notify_all();
                    }
                    catch(const exception &)
                    {
                        publish_batch({shell_file_batch_type_t::entry_failed, request.generation, request.directory, {}, true, true});
                    }
                }
            }

            void run_detail_worker(bool place)
            {
                while(true)
                {
                    request_t request;
                    {
                        unique_lock lock(gate);

                        ready.wait(lock, [&]()
                        {
                            return stopping || (place ? place_request.has_value() : entry_request.has_value());
                        });

                        if(stopping)
                        {
                            return;
                        }

                        auto &pending = place ? place_request : entry_request;
                        request = move(*pending);
                        pending.reset();
                    }

                    auto type = place ? shell_file_batch_type_t::place_detail : shell_file_batch_type_t::entry_detail;

                    try
                    {
                        if(place && !request.entry_list)
                        {
                            auto entry_list = read_place();

                            for(size_t index = 0u;index < entry_list.size();index++)
                            {
                                entry_list[index].index = index;
                                entry_list[index].place = true;
                            }

                            request.entry_list = make_shared<const vector<shell_file_entry_t>>(move(entry_list));

                            if(!publish_batch({shell_file_batch_type_t::place_base, request.generation, {}, request.entry_list, false, false}))
                            {
                                continue;
                            }
                        }

                        auto detail_list = make_shared<vector<shell_file_entry_t>>();
                        size_t batch_count = place ? size_t{1u} : ((request.offset == 0u) ? FIRST_DETAIL_BATCH_COUNT : DETAIL_BATCH_COUNT);
                        size_t end = request.offset + min(batch_count, request.entry_list->size() - request.offset);
                        bool canceled = false;

                        for(;request.offset < end;request.offset++)
                        {
                            {
                                lock_guard lock(gate);
                                canceled = !get_is_current({type, request.generation, {}, {}, false, false});
                            }

                            if(canceled)
                            {
                                break;
                            }

                            try
                            {
                                detail_list->push_back(read_detail((*request.entry_list)[request.offset]));
                            }
                            catch(const exception &)
                            {
                                request.skipped = true;
                            }
                        }

                        if(canceled)
                        {
                            continue;
                        }

                        bool complete = request.offset == request.entry_list->size();

                        if(publish_batch({type, request.generation, request.directory, detail_list, complete, request.skipped}) && !complete)
                        {
                            lock_guard lock(gate);

                            if(get_is_current({type, request.generation, {}, {}, false, false}))
                            {
                                (place ? place_request : entry_request) = move(request);
                            }
                        }

                        ready.notify_all();
                    }
                    catch(const exception &)
                    {
                        publish_batch({place ? shell_file_batch_type_t::place_failed : shell_file_batch_type_t::entry_failed, request.generation, request.directory, {}, true, true});
                    }
                }
            }

        public:
            implementation(dispatcher_t dispatcher, receiver_t receiver, shell_file_provider_t provider) : dispatcher(move(dispatcher)), receiver(move(receiver)), provider(move(provider))
            {
            }

            void start_worker()
            {
                auto owner = shared_from_this();

                try
                {
                    jthread directory_worker([owner]()
                    {
                        owner->run_directory_worker();
                    });

                    directory_worker.detach();

                    jthread detail_worker([owner]()
                    {
                        owner->run_detail_worker(false);
                    });

                    detail_worker.detach();

                    jthread place_worker([owner]()
                    {
                        owner->run_detail_worker(true);
                    });

                    place_worker.detach();
                }
                catch(...)
                {
                    stop_worker();
                    throw;
                }
            }

            uint64_t request_directory(const filesystem::path &directory)
            {
                uint64_t generation = 0u;
                {
                    lock_guard lock(gate);
                    entry_generation++;
                    generation = entry_generation;
                    directory_request = request_t{generation, directory, {}, 0u, false};
                    entry_request.reset();

                    erase_if(batch_queue, [](const shell_file_batch_t &batch)
                    {
                        return ((batch.type == shell_file_batch_type_t::entry_base) || (batch.type == shell_file_batch_type_t::entry_detail)) || (batch.type == shell_file_batch_type_t::entry_failed);
                    });
                }

                ready.notify_all();
                return generation;
            }

            uint64_t request_place_list()
            {
                uint64_t generation = 0u;
                {
                    lock_guard lock(gate);
                    place_generation++;
                    generation = place_generation;
                    place_request = request_t{generation, {}, {}, 0u, false};
                }

                ready.notify_all();
                return generation;
            }

            void cancel_request()
            {
                {
                    lock_guard lock(gate);
                    entry_generation++;
                    place_generation++;
                    delivery_ticket++;
                    directory_request.reset();
                    entry_request.reset();
                    place_request.reset();
                    batch_queue.clear();
                    delivery_pending = false;
                }

                ready.notify_all();
            }

            weak_ptr<uint8_t> get_lifetime_token()
            {
                lock_guard lock(gate);
                return callback_lifetime;
            }

            void stop_worker()
            {
                {
                    lock_guard lock(gate);
                    stopping = true;
                    callback_lifetime.reset();
                    receiver = {};
                    directory_request.reset();
                    entry_request.reset();
                    place_request.reset();
                    batch_queue.clear();
                }

                ready.notify_all();
            }
    };

    shell_file_loader::shell_file_loader(dispatcher_t dispatcher, receiver_t receiver, shell_file_provider_t provider) : state(make_shared<implementation>(move(dispatcher), move(receiver), move(provider)))
    {
        state->start_worker();
    }

    shell_file_loader::~shell_file_loader()
    {
        state->stop_worker();
    }

    uint64_t shell_file_loader::request_directory(const filesystem::path &directory)
    {
        return state->request_directory(directory);
    }

    uint64_t shell_file_loader::request_place_list()
    {
        return state->request_place_list();
    }

    void shell_file_loader::cancel_request()
    {
        state->cancel_request();
    }

    weak_ptr<uint8_t> shell_file_loader::get_lifetime_token() const
    {
        return state->get_lifetime_token();
    }
}