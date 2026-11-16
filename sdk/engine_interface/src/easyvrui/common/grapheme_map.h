#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <string>
#include <vector>

namespace easyvrui
{
    using std::u32string;
    using std::vector;

    class grapheme_map
    {
        private:
            static constexpr char32_t UNICODE_BASIC_MULTILINGUAL_PLANE_LAST = 0xffffu;
            static constexpr uint64_t UTF16_BASIC_MULTILINGUAL_PLANE_UNIT_COUNT = 1u;
            static constexpr uint64_t UTF16_SUPPLEMENTARY_UNIT_COUNT = 2u;
            vector<uint64_t> boundary_list;
            vector<uint64_t> utf16_offset_list;

        public:
            ENGINE_INTERFACE_API explicit grapheme_map(const u32string &text);
            ENGINE_INTERFACE_API const vector<uint64_t> &get_boundary_list() const;
            ENGINE_INTERFACE_API uint64_t get_first_boundary() const;
            ENGINE_INTERFACE_API uint64_t get_last_boundary() const;
            ENGINE_INTERFACE_API uint64_t get_floor_boundary(uint64_t position) const;
            ENGINE_INTERFACE_API uint64_t get_ceiling_boundary(uint64_t position) const;
            ENGINE_INTERFACE_API uint64_t get_previous_boundary(uint64_t position) const;
            ENGINE_INTERFACE_API uint64_t get_next_boundary(uint64_t position) const;
            ENGINE_INTERFACE_API uint64_t get_boundary_from_utf16(uint64_t position, bool trailing) const;
    };
}