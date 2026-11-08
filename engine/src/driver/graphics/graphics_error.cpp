#include "graphics_error.h"
#include <d3d11.h>
#include <d2d1.h>
#include <cstdint>
#include <source_location>
#include <sstream>
#include <string_view>
#include <string>
#include <vector>

using namespace std;

string graphics_error::get_error_code(int32_t result)
{
    ostringstream code;
    (((code << "0x") << hex) << uppercase) << static_cast<uint32_t>(result);
    return code.str();
}

graphics_error::graphics_error(int32_t result, string_view expression, const char *operation, const source_location &location) : engine_error(error_key_t::windows_graphics_call_failed, vector<string>{operation, get_error_code(result)}, location, (("SUCCEEDED(" + string(expression)) + ")")), recovery_required((result == static_cast<int32_t>(D2DERR_RECREATE_TARGET)) || ((result == static_cast<int32_t>(DXGI_ERROR_DEVICE_REMOVED)) || ((result == static_cast<int32_t>(DXGI_ERROR_DEVICE_RESET)) || ((result == static_cast<int32_t>(DXGI_ERROR_DEVICE_HUNG)) || (result == static_cast<int32_t>(DXGI_ERROR_DRIVER_INTERNAL_ERROR)))))), drawing_invalid((result == static_cast<int32_t>(E_INVALIDARG)) || (result == static_cast<int32_t>(D2DERR_BAD_NUMBER)))
{
}

bool graphics_error::requires_recovery() const
{
    return recovery_required;
}

bool graphics_error::is_drawing_invalid() const
{
    return drawing_invalid;
}