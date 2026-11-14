#pragma once

#include "engine_interface_api.h"
#include "error.h"
#include <json.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace easyvr
{
    using std::string;
    using std::u32string;

    struct font_t
    {
        static constexpr uint64_t DEFAULT_SIZE = uint64_t{18u};
        u32string family = U"Segoe UI";
        uint64_t size = DEFAULT_SIZE;
        bool bold = false;
        bool italic = false;

        bool operator==(const font_t &other) const = default;
    };

    struct rectangle_t
    {
        uint64_t left = 0u;
        uint64_t top = 60u;
        uint64_t width = 160u;
        uint64_t height = 40u;

        bool operator==(const rectangle_t &other) const = default;
    };

    using json = nlohmann::json;
    ENGINE_INTERFACE_API string encode_json(const json &value);
    ENGINE_INTERFACE_API double read_number(const json &value, const string &field);
    ENGINE_INTERFACE_API uint64_t convert_to_coordinate(double value);
    ENGINE_INTERFACE_API void validate_name(const u32string &name);
}