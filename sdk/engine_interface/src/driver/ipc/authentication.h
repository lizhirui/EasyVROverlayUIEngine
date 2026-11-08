#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <string>
#include <string_view>

namespace wire
{
    using std::string;
    using std::string_view;
    ENGINE_INTERFACE_API string generate_random_hex(size_t byte_count);
    ENGINE_INTERFACE_API string calculate_hmac_sha256_hex(string_view key, string_view message);
}