#include "geometry_encode.h"
#include "common/protocol_key.h"
#include "common/error.h"
#include "common/value.h"
#include <json.hpp>
#include <cstddef>
#include <string>
#include <string_view>

using namespace std;

nlohmann::json encode_vec3(const vec3_t &value)
{
    return json::array({value.x, value.y, value.z});
}

nlohmann::json encode_quat(const quat_t &value)
{
    return json::array({value.x, value.y, value.z, value.w});
}

nlohmann::json encode_pose(const pose_t &value)
{
    return json{{get_common_key(common_key_t::position), encode_vec3(value.position)}, {get_common_key(common_key_t::rotation), encode_quat(value.rotation)}};
}

vec3_t decode_vec3(const nlohmann::json &value, string_view field)
{
    static constexpr size_t VECTOR_COMPONENT_COUNT = 3u;
    static constexpr size_t X_COMPONENT = 0u;
    static constexpr size_t Y_COMPONENT = 1u;
    static constexpr size_t Z_COMPONENT = 2u;
    REQUIRE(value.is_array() && (value.size() == VECTOR_COMPONENT_COUNT), error_key_t::three_component_required);
    return vec3_t{read_number(value.at(X_COMPONENT), field), read_number(value.at(Y_COMPONENT), field), read_number(value.at(Z_COMPONENT), field)};
}