#include "display_monitor.h"
#include <filesystem>
#include <utility>
#include <string_view>
#include <windows.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

using namespace std;
using Microsoft::WRL::ComPtr;

vector<display_monitor_t> display_monitor::get_monitor_list()
{
    static constexpr wstring_view DEVICE_PREFIX = LR"(\\.\)";
    ComPtr<IDXGIFactory1> factory;

    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
    {
        return {};
    }

    // Keep the output order and eligibility checks in sync with the engine's screen capture.
    vector<display_monitor_t> monitor_list;

    for(uint32_t adapter_index = 0u;;adapter_index++)
    {
        ComPtr<IDXGIAdapter1> adapter;

        if(FAILED(factory->EnumAdapters1(adapter_index, (&adapter))))
        {
            break;
        }

        DXGI_ADAPTER_DESC1 adapter_description{};

        if(FAILED(adapter->GetDesc1(&adapter_description)))
        {
            continue;
        }

        for(uint32_t output_index = 0u;;output_index++)
        {
            ComPtr<IDXGIOutput> output;

            if(FAILED(adapter->EnumOutputs(output_index, (&output))))
            {
                break;
            }

            DXGI_OUTPUT_DESC description{};

            if(FAILED(output->GetDesc(&description)) || !description.AttachedToDesktop)
            {
                continue;
            }

            const int64_t WIDTH = static_cast<int64_t>(description.DesktopCoordinates.right) - static_cast<int64_t>(description.DesktopCoordinates.left);
            const int64_t HEIGHT = static_cast<int64_t>(description.DesktopCoordinates.bottom) - static_cast<int64_t>(description.DesktopCoordinates.top);

            if((WIDTH <= 0) || (HEIGHT <= 0))
            {
                continue;
            }

            ComPtr<IDXGIOutput1> output1;

            if(FAILED(output.As(&output1)))
            {
                continue;
            }

            display_monitor_t monitor;
            monitor.screen_id = static_cast<uint64_t>(monitor_list.size());
            monitor.monitor_key = filesystem::path(description.DeviceName).u32string();
            wstring_view device_name(description.DeviceName);

            if(device_name.starts_with(DEVICE_PREFIX))
            {
                device_name.remove_prefix(DEVICE_PREFIX.size());
            }

            monitor.display_name = filesystem::path(device_name).u32string();
            monitor.left = description.DesktopCoordinates.left;
            monitor.top = description.DesktopCoordinates.top;
            monitor.width = static_cast<uint64_t>(WIDTH);
            monitor.height = static_cast<uint64_t>(HEIGHT);
            MONITORINFO monitor_info{};
            monitor_info.cbSize = sizeof(monitor_info);
            monitor.primary = GetMonitorInfoW(description.Monitor, &monitor_info) && ((monitor_info.dwFlags & MONITORINFOF_PRIMARY) != 0u);

            for(uint32_t monitor_index = 0u;;monitor_index++)
            {
                DISPLAY_DEVICEW monitor_device{};
                monitor_device.cb = sizeof(monitor_device);

                if(!EnumDisplayDevicesW(description.DeviceName, monitor_index, &monitor_device, EDD_GET_DEVICE_INTERFACE_NAME))
                {
                    break;
                }

                if((monitor_device.StateFlags & DISPLAY_DEVICE_ACTIVE) == 0u)
                {
                    continue;
                }

                if(monitor_device.DeviceID[0u] != L'\0')
                {
                    monitor.monitor_key = filesystem::path(monitor_device.DeviceID).u32string();
                }

                if(monitor_device.DeviceString[0u] != L'\0')
                {
                    auto label = filesystem::path(monitor_device.DeviceString).u32string();
                    monitor.display_name = ((move(label) + U" (") + monitor.display_name) + U")";
                }

                break;
            }

            monitor_list.push_back(move(monitor));
        }
    }

    return monitor_list;
}