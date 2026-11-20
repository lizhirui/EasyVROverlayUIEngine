#pragma once

#include <openvr.h>
#include <exception>
#include <source_location>
#include <string_view>

using std::source_location;
using std::string_view;
void check_vr_condition(vr::EVROverlayError error, string_view expression, const char *operation, const source_location &location = source_location::current());
void check_vr_condition(vr::EVRInputError error, string_view expression, const char *operation, const source_location &location = source_location::current());
bool is_steamvr_connection_error(const std::exception &error) noexcept;

#define CHECK_VR(error, operation) check_vr_condition((error), #error, (operation))