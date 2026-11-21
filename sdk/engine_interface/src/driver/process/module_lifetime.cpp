#include "module_lifetime.h"
#include "easyvrui/localization/require.h"
#include "easyvrui/localization/error.h"
#include <Windows.h>
#include <memory>
#include <utility>

using namespace std;

class module_lifetime::implementation
{
    private:
        HMODULE module = nullptr;
        PTP_WAIT wait = nullptr;
        HANDLE thread = nullptr;

        static void CALLBACK release_module(PTP_CALLBACK_INSTANCE instance, void *context, PTP_WAIT, TP_WAIT_RESULT)
        {
            auto pending = unique_ptr<implementation>(static_cast<implementation *>(context));
            HMODULE retired_module = exchange(pending->module, nullptr);
            pending.reset();
            FreeLibraryWhenCallbackReturns(instance, retired_module);
        }

    public:
        implementation()
        {
            easyvrui::REQUIRE_TRANSPORT(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&release_module), &module) != FALSE, easyvrui::language_key_t::operation_failed);
            wait = CreateThreadpoolWait(&release_module, this, nullptr);

            if(wait == nullptr)
            {
                FreeLibrary(module);
                throw easyvrui::localized_runtime_error(easyvrui::language_key_t::operation_failed);
            }
        }

        ~implementation()
        {
            if(wait != nullptr)
            {
                CloseThreadpoolWait(wait);
            }

            if(thread != nullptr)
            {
                CloseHandle(thread);
            }

            if(module != nullptr)
            {
                FreeLibrary(module);
            }
        }

        static void schedule_release(unique_ptr<implementation> pending) noexcept
        {
            if(DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &pending->thread, SYNCHRONIZE, FALSE, 0u) == FALSE)
            {
                pending->thread = OpenThread(SYNCHRONIZE, FALSE, GetCurrentThreadId());

                if(pending->thread == nullptr)
                {
                    // Keep the DLL loaded while this thread can still run its cleanup code.
                    pending->module = nullptr;
                    return;
                }
            }

            auto release = pending.release();
            SetThreadpoolWait(release->wait, release->thread, nullptr);
        }
};

module_lifetime::module_lifetime() : state(make_unique<implementation>())
{
}

module_lifetime::~module_lifetime()
{
    implementation::schedule_release(move(state));
}