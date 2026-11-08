#pragma once

#include "common/error_diagnostic.h"
#include <json.hpp>
#include <exception>
#include <source_location>

nlohmann::json encode_error_diagnostic(const error_diagnostic &diagnostic);
nlohmann::json encode_error_payload(const std::exception &error, const std::source_location &location = std::source_location::current());