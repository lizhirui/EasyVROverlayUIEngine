#include "desktop_status.h"
#include "../application_support.h"
#include <easyvrui.h>
#include <Windows.h>
#include <netlistmgr.h>
#include <wrl/client.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace std;

u32string desktop_status::get_clock_text()
{
    SYSTEMTIME local{};
    GetLocalTime(&local);
    int32_t date_size = GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0u, &local, L"yyyy-MM-dd dddd", nullptr, 0, nullptr);
    int32_t time_size = GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0u, &local, nullptr, nullptr, 0);

    if((date_size <= 0) || (time_size <= 0))
    {
        return U"--:--";
    }

    vector<wchar_t> date_buffer(static_cast<size_t>(date_size));
    vector<wchar_t> time_buffer(static_cast<size_t>(time_size));

    if((GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0u, &local, L"yyyy-MM-dd dddd", date_buffer.data(), date_size, nullptr) == 0) || (GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0u, &local, nullptr, time_buffer.data(), time_size) == 0))
    {
        return U"--:--";
    }

    return desktop_support::convert_wstr_to_u32str((wstring(date_buffer.data()) + L" ") + wstring(time_buffer.data()));
}

class desktop_status::network_monitor
{
    private:
        static constexpr chrono::seconds REFRESH_INTERVAL{5};
        atomic<network_state_t> state{network_state_t::unknown};
        jthread worker;

        void refresh_network(stop_token stop)
        {
            if(FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
            {
                return;
            }

            Microsoft::WRL::ComPtr<INetworkListManager> manager;
            condition_variable_any condition;
            mutex wait_lock;
            unique_lock guard(wait_lock);

            while(!stop.stop_requested())
            {
                if(!manager)
                {
                    CoCreateInstance(CLSID_NetworkListManager, nullptr, CLSCTX_ALL, IID_PPV_ARGS(manager.GetAddressOf()));
                }

                VARIANT_BOOL connected = VARIANT_FALSE;
                network_state_t value = network_state_t::unknown;

                if(manager && SUCCEEDED(manager->get_IsConnectedToInternet(&connected)))
                {
                    value = (connected == VARIANT_TRUE) ? network_state_t::online : network_state_t::offline;
                }
                else
                {
                    manager.Reset();
                }

                state.store(value);

                condition.wait_for(guard, stop, REFRESH_INTERVAL, []()
                {
                    return false;
                });
            }

            manager.Reset();
            CoUninitialize();
        }

    public:
        network_monitor() : worker([this](stop_token stop)
        {
            refresh_network(stop);

        })
        {
        }

        network_state_t get_state() const
        {
            return state.load();
        }
};

desktop_status::network_state_t desktop_status::get_network_state()
{
    static network_monitor monitor;
    return monitor.get_state();
}