#include "stop_signal.h"
#include "common/error.h"
#include <Windows.h>
#include <atomic>

using namespace std;

class stop_signal::implementation
{
    private:
        inline static atomic<bool> stop_requested = false;

        static BOOL WINAPI handle_console_signal(DWORD signal)
        {
            if(((signal == CTRL_C_EVENT) || (signal == CTRL_BREAK_EVENT)) || (signal == CTRL_CLOSE_EVENT))
            {
                stop_requested = true;
                return TRUE;
            }

            return FALSE;
        }

    public:
        static void install()
        {
            if(!SetConsoleCtrlHandler(handle_console_signal, TRUE))
            {
                fail(error_key_t::stop_handler_failed);
            }
        }

        static void uninstall()
        {
            SetConsoleCtrlHandler(handle_console_signal, FALSE);
        }

        static void request()
        {
            stop_requested = true;
        }

        static bool is_requested()
        {
            return stop_requested.load();
        }
};

stop_signal::stop_signal()
{
    implementation::install();
}

stop_signal::~stop_signal()
{
    implementation::uninstall();
}

stop_signal &stop_signal::get_instance()
{
    static stop_signal instance;
    return instance;
}

void stop_signal::request()
{
    implementation::request();
}

bool stop_signal::is_requested() const
{
    return implementation::is_requested();
}