#include "check_vr.h"
#include "common/error.h"
#include <openvr.h>
#include <cstdint>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

using namespace std;

class steamvr_connection_error : public engine_error
{
    public:
        using engine_error::engine_error;
};

bool is_steamvr_connection_error(const exception &error) noexcept
{
    return dynamic_cast<const steamvr_connection_error *>(&error) != nullptr;
}

void check_vr_condition(vr::EVROverlayError error, string_view expression, const char *operation, const source_location &location)
{
    if(error != vr::VROverlayError_None)
    {
        fail(error_key_t::openvr_overlay_call_failed, vector<string>{operation, to_string(static_cast<int32_t>(error))}, location, (string(expression) + " == vr::VROverlayError_None"));
    }
}

void check_vr_condition(vr::EVRInputError error, string_view expression, const char *operation, const source_location &location)
{
    if((error == vr::VRInputError_IPCError) || (error == vr::VRInputError_InvalidHandle))
    {
        throw steamvr_connection_error(error_key_t::openvr_input_call_failed, {operation, to_string(static_cast<int32_t>(error))}, location, (string(expression) + " == vr::VRInputError_None"));
    }

    if(error != vr::VRInputError_None)
    {
        fail(error_key_t::openvr_input_call_failed, vector<string>{operation, to_string(static_cast<int32_t>(error))}, location, (string(expression) + " == vr::VRInputError_None"));
    }
}