#include "dialog_future.h"
#include "common/error.h"
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

namespace easyvrui
{
    using namespace std;

    class dialog_future::implementation
    {
        private:
            friend class dialog_future;
            function<void(optional<chrono::steady_clock::time_point>)> pump_owner;
            thread::id owner_thread;
            bool complete = false;
            json result;

            void require_owner_thread() const
            {
                REQUIRE(owner_thread == this_thread::get_id(), error_key_t::owning_thread_required);
            }

        public:
            explicit implementation(function<void(optional<chrono::steady_clock::time_point>)> handler) : pump_owner(move(handler)), owner_thread(this_thread::get_id())
            {
            }
    };

    dialog_future::dialog_future(function<void(optional<chrono::steady_clock::time_point>)> pump_owner) : state(make_unique<implementation>(move(pump_owner)))
    {
    }

    dialog_future::~dialog_future() = default;

    bool dialog_future::is_done() const
    {
        state->require_owner_thread();
        return state->complete;
    }

    bool dialog_future::wait_for(chrono::milliseconds timeout)
    {
        state->require_owner_thread();

        if(timeout <= chrono::milliseconds::zero())
        {
            return state->complete;
        }

        auto now = chrono::steady_clock::now();
        auto maximum_timeout = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::time_point::max() - now);
        auto deadline = (timeout >= maximum_timeout) ? chrono::steady_clock::time_point::max() : (now + timeout);

        while(!state->complete)
        {
            if(chrono::steady_clock::now() >= deadline)
            {
                return false;
            }

            state->pump_owner(deadline);
        }

        return true;
    }

    json dialog_future::get_result()
    {
        state->require_owner_thread();

        while(!state->complete)
        {
            state->pump_owner(nullopt);
        }

        return state->result;
    }

    void dialog_future::finish(const json &value)
    {
        state->require_owner_thread();

        if(!state->complete)
        {
            state->result = value;
            state->complete = true;
        }
    }
}