#include "stop_signal.h"
#include "common/error.h"
#include <Windows.h>
#include <atomic>
#include <memory>

using namespace std;

class stop_signal::implementation
{
    private:
        inline static atomic<bool> stop_requested = false;
        inline static HANDLE stop_event = nullptr;
        HANDLE service_stop = nullptr;
        HANDLE service_lifetime = nullptr;

        static BOOL WINAPI handle_console_signal(DWORD signal)
        {
            if(((signal == CTRL_C_EVENT) || (signal == CTRL_BREAK_EVENT)) || (signal == CTRL_CLOSE_EVENT))
            {
                request();
                return TRUE;
            }

            return FALSE;
        }

    public:
        implementation()
        {
            stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            REQUIRE(stop_event != nullptr, error_key_t::stop_handler_failed);

            if(!SetConsoleCtrlHandler(handle_console_signal, TRUE))
            {
                CloseHandle(stop_event);
                fail(error_key_t::stop_handler_failed);
            }
        }

        ~implementation()
        {
            SetConsoleCtrlHandler(handle_console_signal, FALSE);
            CloseHandle(stop_event);

            if(service_stop != nullptr)
            {
                CloseHandle(service_stop);
            }

            if(service_lifetime != nullptr)
            {
                CloseHandle(service_lifetime);
            }
        }

        void watch_service(const wchar_t *stop_name, const wchar_t *lifetime_name)
        {
            service_stop = OpenEventW(SYNCHRONIZE, FALSE, stop_name);
            service_lifetime = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, lifetime_name);
            REQUIRE((service_stop != nullptr) && (service_lifetime != nullptr), error_key_t::stop_handler_failed);
        }

        static void request()
        {
            stop_requested = true;
            SetEvent(stop_event);
        }

        bool wait_for_event(HANDLE event, HANDLE process, HANDLE cancel, DWORD timeout) const
        {
            HANDLE handle_list[6u]{stop_event};
            DWORD count = 1u;

            for(HANDLE handle : {process, cancel, service_stop, service_lifetime})
            {
                if(handle != nullptr)
                {
                    handle_list[count++] = handle;
                }
            }

            DWORD ready_index = count;
            handle_list[count++] = event;
            DWORD result = WaitForMultipleObjects(count, handle_list, FALSE, timeout);

            if((result < count) && (handle_list[result] == service_lifetime))
            {
                ReleaseMutex(service_lifetime);
                request();
            }
            else if(((result >= WAIT_ABANDONED_0) && (result < (WAIT_ABANDONED_0 + count))) && (handle_list[(result - WAIT_ABANDONED_0)] == service_lifetime))
            {
                ReleaseMutex(service_lifetime);
                request();
            }

            return result == (WAIT_OBJECT_0 + ready_index);
        }

        bool is_requested() const
        {
            if(!stop_requested.load() && (service_stop != nullptr))
            {
                DWORD result = WaitForSingleObject(service_lifetime, 0u);

                if((result == WAIT_OBJECT_0) || (result == WAIT_ABANDONED))
                {
                    ReleaseMutex(service_lifetime);
                }

                if((result != WAIT_TIMEOUT) || (WaitForSingleObject(service_stop, 0u) != WAIT_TIMEOUT))
                {
                    request();
                }
            }

            return stop_requested.load();
        }
};

stop_signal::stop_signal() : state(make_unique<implementation>())
{
}

stop_signal::~stop_signal() = default;

stop_signal &stop_signal::get_instance()
{
    static stop_signal instance;
    return instance;
}

void stop_signal::request()
{
    implementation::request();
}

void stop_signal::watch_service(const wchar_t *stop_name, const wchar_t *lifetime_name)
{
    state->watch_service(stop_name, lifetime_name);
}

bool stop_signal::is_requested() const
{
    return state->is_requested();
}

bool stop_signal::wait_for_event(void *event, void *process, void *cancel, uint32_t timeout) const
{
    return state->wait_for_event(event, process, cancel, static_cast<DWORD>(timeout));
}