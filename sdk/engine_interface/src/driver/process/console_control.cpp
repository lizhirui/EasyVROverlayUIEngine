#include "console_control.h"
#include "easyvrui/common/require.h"
#include "common/error.h"
#include <Windows.h>
#include <cstddef>
#include <mutex>

namespace easyvrui
{
    using namespace std;

    class console_control::implementation
    {
        private:
            inline static mutex lock;
            inline static size_t reference_count = 0u;

            static BOOL WINAPI handle_signal(DWORD type)
            {
                return (type == CTRL_C_EVENT) ? TRUE : FALSE;
            }

        public:
            static void acquire_handler()
            {
                lock_guard guard(lock);

                if(reference_count == 0u)
                {
                    REQUIRE(SetConsoleCtrlHandler(handle_signal, TRUE) != FALSE, error_key_t::operation_failed);
                }

                reference_count++;
            }

            static void release_handler() noexcept
            {
                lock_guard guard(lock);
                reference_count--;

                if(reference_count == 0u)
                {
                    SetConsoleCtrlHandler(handle_signal, FALSE);
                }
            }
    };

    console_control::console_control()
    {
        implementation::acquire_handler();
    }

    console_control::~console_control()
    {
        implementation::release_handler();
    }
}