#pragma once

#include "common/error_diagnostic.h"
#include "engine_interface_api.h"
#include <json.hpp>
#include <exception>
#include <source_location>

namespace easyvrui
{
    ENGINE_INTERFACE_API nlohmann::json encode_error_diagnostic(const error_diagnostic &diagnostic);
    ENGINE_INTERFACE_API error_diagnostic decode_error_diagnostic(const nlohmann::json &value, const std::source_location &location = std::source_location::current());
    ENGINE_INTERFACE_API nlohmann::json encode_error_payload(const std::exception &error, const std::source_location &location = std::source_location::current());
}