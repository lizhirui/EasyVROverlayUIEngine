#include "dialog_future.h"
#include "common/error.h"
#include <chrono>
#include <functional>
#include <optional>
#include <thread>
#include <utility>

namespace easyvr
{
    using namespace std;

    dialog_future::dialog_future(function<void(optional<chrono::steady_clock::time_point>)> pump_owner) : pump_owner(move(pump_owner)), owner_thread(this_thread::get_id())
    {
    }

    void dialog_future::require_owner_thread() const
    {
        REQUIRE(owner_thread == this_thread::get_id(), error_key_t::owning_thread_required);
    }

    bool dialog_future::is_done() const
    {
        require_owner_thread();
        return complete;
    }

    bool dialog_future::wait_for(chrono::milliseconds timeout)
    {
        require_owner_thread();

        if(timeout <= chrono::milliseconds::zero())
        {
            return complete;
        }

        auto now = chrono::steady_clock::now();
        auto maximum_timeout = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::time_point::max() - now);
        auto deadline = (timeout >= maximum_timeout) ? chrono::steady_clock::time_point::max() : (now + timeout);

        while(!complete)
        {
            if(chrono::steady_clock::now() >= deadline)
            {
                return false;
            }

            pump_owner(deadline);
        }

        return true;
    }

    json dialog_future::get_result()
    {
        require_owner_thread();

        while(!complete)
        {
            pump_owner(nullopt);
        }

        return result;
    }

    void dialog_future::finish(const json &value)
    {
        require_owner_thread();

        if(!complete)
        {
            result = value;
            complete = true;
        }
    }
}