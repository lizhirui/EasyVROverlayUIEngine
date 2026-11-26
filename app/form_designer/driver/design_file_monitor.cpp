#include "design_file_monitor.h"
#include <json.hpp>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

using namespace std;

class design_file_monitor::implementation
{
    private:
        static constexpr chrono::milliseconds CHECK_INTERVAL{1500};
        mutex gate;
        condition_variable wake;
        vector<design_file_watch_t> watch_list;
        receiver_t receiver;
        bool immediate = false;
        bool started = false;
        bool stopped = false;

        void check_watch_list()
        {
            unique_lock lock(gate);

            while(!stopped)
            {
                wake.wait_for(lock, CHECK_INTERVAL, [this]()
                {
                    return stopped || immediate;
                });

                if(stopped)
                {
                    return;
                }

                immediate = false;
                auto current_list = watch_list;
                auto receive = receiver;
                lock.unlock();

                for(auto &watch : current_list)
                {
                    auto result = read_change(move(watch), true);
                    bool deliver = false;
                    {
                        lock_guard guard(gate);
                        deliver = !stopped && static_cast<bool>(result.snapshot);
                    }

                    if(deliver && receive)
                    {
                        try
                        {
                            receive(move(result));
                        }
                        catch(const exception &)
                        {
                        }
                    }
                    {
                        lock_guard guard(gate);

                        if(stopped || immediate)
                        {
                            break;
                        }
                    }
                }

                lock.lock();
            }
        }

    public:
        void set_watch_list(const shared_ptr<implementation> &self, vector<design_file_watch_t> value, receiver_t callback, bool check_now)
        {
            lock_guard lock(gate);

            if(stopped)
            {
                return;
            }

            watch_list = move(value);
            receiver = move(callback);
            immediate = immediate || check_now;

            if(!started && !watch_list.empty())
            {
                thread([self]()
                {
                    self->check_watch_list();
                })

                .detach();
                started = true;
            }

            wake.notify_one();
        }

        void stop_monitor()
        {
            lock_guard lock(gate);
            stopped = true;
            watch_list.clear();
            receiver = {};
            wake.notify_one();
        }
};

design_file_monitor::design_file_monitor() : state(make_shared<implementation>())
{
}

design_file_monitor::~design_file_monitor()
{
    stop_monitor();
}

void design_file_monitor::set_watch_list(vector<design_file_watch_t> watch_list, receiver_t receiver, bool check_now)
{
    state->set_watch_list(state, move(watch_list), move(receiver), check_now);
}

void design_file_monitor::stop_monitor()
{
    state->stop_monitor();
}

design_file_change_t design_file_monitor::read_change(design_file_watch_t watch, bool debounce)
{
    static constexpr size_t READ_ATTEMPT_COUNT = 3u;
    design_file_change_t result;
    result.watch = move(watch);

    try
    {
        for(size_t index = 0u;index < READ_ATTEMPT_COUNT;index++)
        {
            result.snapshot = design_file::inspect_file(result.watch.path, result.watch.fingerprint, debounce);

            if(((!result.snapshot || !result.snapshot->fingerprint.metadata.exists) || (result.watch.fingerprint && (result.watch.fingerprint->hash == result.snapshot->fingerprint.hash))) || nlohmann::json::accept(result.snapshot->text))
            {
                break;
            }
        }
    }
    catch(const exception &)
    {
        result.snapshot.reset();
        result.error = current_exception();
    }

    return result;
}

void design_file_monitor::request_check(design_file_watch_t watch, receiver_t receiver)
{
    thread([watch = move(watch), receiver = move(receiver)]() mutable
    {
        auto result = read_change(move(watch), false);

        try
        {
            receiver(move(result));
        }
        catch(const exception &)
        {
        }
    })

    .detach();
}