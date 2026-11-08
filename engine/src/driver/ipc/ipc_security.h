#pragma once

#include <cstddef>
#include <cstdint>
#include <source_location>
#include <string>
#include <string_view>

using std::source_location;
using std::string;
using std::string_view;
void require_security_status_condition(int32_t status, string_view expression, const source_location &location = source_location::current());
string generate_random_hex(size_t byte_count);
string calculate_hmac_sha256_hex(string_view key, string_view message);

#define REQUIRE_SECURITY_STATUS(status) require_security_status_condition((status), #status)