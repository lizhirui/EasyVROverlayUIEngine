#include "screen_list.h"
#include "../application_support.h"
#include <easyvrui.h>
#include <Windows.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;
using Microsoft::WRL::ComPtr;

vector<screen_option_t> get_available_screen_option_list()
{
    vector<screen_option_t> result;
    ComPtr<IDXGIFactory1> factory;

    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()))))
    {
        return result;
    }

    for(uint32_t adapter_index = 0u;;adapter_index++)
    {
        ComPtr<IDXGIAdapter1> adapter;
        HRESULT adapter_result = factory->EnumAdapters1(adapter_index, adapter.GetAddressOf());

        if(adapter_result == DXGI_ERROR_NOT_FOUND)
        {
            break;
        }

        if(FAILED(adapter_result))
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
            HRESULT output_result = adapter->EnumOutputs(output_index, output.GetAddressOf());

            if(output_result == DXGI_ERROR_NOT_FOUND)
            {
                break;
            }

            if(FAILED(output_result))
            {
                break;
            }

            DXGI_OUTPUT_DESC description{};

            if(FAILED(output->GetDesc(&description)) || !description.AttachedToDesktop)
            {
                continue;
            }

            if((description.DesktopCoordinates.right <= description.DesktopCoordinates.left) || (description.DesktopCoordinates.bottom <= description.DesktopCoordinates.top))
            {
                continue;
            }

            ComPtr<IDXGIOutput1> capture_output;

            if(FAILED(output.As(&capture_output)))
            {
                continue;
            }

            uint64_t width = static_cast<uint64_t>(description.DesktopCoordinates.right - description.DesktopCoordinates.left);
            uint64_t height = static_cast<uint64_t>(description.DesktopCoordinates.bottom - description.DesktopCoordinates.top);
            uint64_t screen_id = static_cast<uint64_t>(result.size());
            u32string name = (((((((U"Screen " + demo_support::convert_str_to_u32str(to_string(screen_id + 1u))) + U" · ") + demo_support::convert_wstr_to_u32str(description.DeviceName)) + U" (") + demo_support::convert_str_to_u32str(to_string(width))) + U" x ") + demo_support::convert_str_to_u32str(to_string(height))) + U")";
            result.push_back(screen_option_t{screen_id, move(name), width, height});
        }
    }

    return result;
}