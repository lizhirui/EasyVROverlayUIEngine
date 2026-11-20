#include "desktop_status.h"
#include "../application_support.h"
#include <easyvrui.h>
#include <Windows.h>
#include <netlistmgr.h>
#include <wrl/client.h>
#include <cstdint>
#include <string>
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

desktop_status::network_state_t desktop_status::get_network_state()
{
    HRESULT initialization = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool uninitialize = SUCCEEDED(initialization);

    if(FAILED(initialization) && (initialization != RPC_E_CHANGED_MODE))
    {
        return network_state_t::unknown;
    }

    Microsoft::WRL::ComPtr<INetworkListManager> manager;
    HRESULT creation = CoCreateInstance(CLSID_NetworkListManager, nullptr, CLSCTX_ALL, IID_PPV_ARGS(manager.GetAddressOf()));
    VARIANT_BOOL connected = VARIANT_FALSE;
    HRESULT query = SUCCEEDED(creation) ? manager->get_IsConnectedToInternet(&connected) : creation;
    manager.Reset();

    if(uninitialize)
    {
        CoUninitialize();
    }

    if(FAILED(query))
    {
        return network_state_t::unknown;
    }

    return (connected == VARIANT_TRUE) ? network_state_t::online : network_state_t::offline;
}