#pragma once

#include "geometry/pose.h"
#include <json.hpp>
#include <string>
#include <string_view>

nlohmann::json encode_vec3(const vec3_t &value);
nlohmann::json encode_quat(const quat_t &value);
nlohmann::json encode_pose(const pose_t &value);
vec3_t decode_vec3(const nlohmann::json &value, std::string_view field);