#include "desktop_pointer_input.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

using namespace std;

desktop_pointer_position_t desktop_pointer_input::map_position(const screen_info_t &screen, const virtual_desktop_t &desktop, double horizontal, double vertical)
{
    if((!isfinite(horizontal) || !isfinite(vertical)) || ((((screen.width == 0u) || (screen.height == 0u)) || (desktop.width <= 0)) || (desktop.height <= 0)))
    {
        return {};
    }

    double u = clamp(horizontal, 0.0, 1.0);
    double v = clamp(vertical, 0.0, 1.0);
    int64_t x_span = static_cast<int64_t>(screen.width - size_t{1u});
    int64_t y_span = static_cast<int64_t>(screen.height - size_t{1u});
    int64_t x = static_cast<int64_t>(screen.left) + static_cast<int64_t>(llround(u * static_cast<double>(x_span)));
    int64_t y = static_cast<int64_t>(screen.top) + static_cast<int64_t>(llround(v * static_cast<double>(y_span)));
    int64_t desktop_x_span = max(int64_t{1}, static_cast<int64_t>(desktop.width) - int64_t{1});
    int64_t desktop_y_span = max(int64_t{1}, static_cast<int64_t>(desktop.height) - int64_t{1});
    int64_t relative_x = clamp(x - static_cast<int64_t>(desktop.left), int64_t{0}, desktop_x_span);
    int64_t relative_y = clamp(y - static_cast<int64_t>(desktop.top), int64_t{0}, desktop_y_span);
    uint32_t absolute_x = static_cast<uint32_t>(llround((static_cast<double>(relative_x) * 65535.0) / static_cast<double>(desktop_x_span)));
    uint32_t absolute_y = static_cast<uint32_t>(llround((static_cast<double>(relative_y) * 65535.0) / static_cast<double>(desktop_y_span)));
    return {static_cast<int32_t>(x), static_cast<int32_t>(y), absolute_x, absolute_y};
}

bool desktop_pointer_input::send_pointer(const screen_info_t &screen, double horizontal, double vertical, string_view action, int64_t steps, bool horizontal_scroll) const
{
    virtual_desktop_t desktop{GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN), GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    auto position = map_position(screen, desktop, horizontal, vertical);

    if((desktop.width <= 0) || (desktop.height <= 0))
    {
        return false;
    }

    INPUT input_list[2u]{};
    input_list[0u].type = INPUT_MOUSE;
    input_list[0u].mi.dx = static_cast<LONG>(position.absolute_x);
    input_list[0u].mi.dy = static_cast<LONG>(position.absolute_y);
    input_list[0u].mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    uint32_t input_count = 1u;

    if(action != "move")
    {
        auto &input = input_list[1u];
        input.type = INPUT_MOUSE;
        input_count++;

        if(action == "down")
        {
            input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        }
        else if(action == "up")
        {
            input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
        }
        else if(action == "scroll")
        {
            int64_t maximum_step = static_cast<int64_t>(numeric_limits<int32_t>::max()) / static_cast<int64_t>(WHEEL_DELTA);
            int64_t minimum_step = static_cast<int64_t>(numeric_limits<int32_t>::min()) / static_cast<int64_t>(WHEEL_DELTA);
            int64_t amount = clamp(steps, minimum_step, maximum_step) * static_cast<int64_t>(WHEEL_DELTA);
            input.mi.mouseData = static_cast<DWORD>(static_cast<int32_t>(amount));
            input.mi.dwFlags = horizontal_scroll ? MOUSEEVENTF_HWHEEL : MOUSEEVENTF_WHEEL;
        }
        else
        {
            return false;
        }
    }

    return SendInput(input_count, input_list, sizeof(INPUT)) == input_count;
}