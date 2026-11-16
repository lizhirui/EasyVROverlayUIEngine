#include "grapheme_map.h"
#include "text_engine.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    grapheme_map::grapheme_map(const u32string &text)
    {
        utf16_offset_list.reserve(text.size() + static_cast<size_t>(1u));
        utf16_offset_list.push_back(0u);
        uint64_t utf16_offset = 0u;

        for(char32_t character : text)
        {
            utf16_offset += (character <= UNICODE_BASIC_MULTILINGUAL_PLANE_LAST) ? UTF16_BASIC_MULTILINGUAL_PLANE_UNIT_COUNT : UTF16_SUPPLEMENTARY_UNIT_COUNT;
            utf16_offset_list.push_back(utf16_offset);
        }

        static thread_local ::text_engine engine;
        boundary_list = engine.get_grapheme_boundary_list(text);

        if(boundary_list.empty())
        {
            boundary_list.push_back(0u);
        }
    }

    const vector<uint64_t> &grapheme_map::get_boundary_list() const
    {
        return boundary_list;
    }

    uint64_t grapheme_map::get_first_boundary() const
    {
        return boundary_list.front();
    }

    uint64_t grapheme_map::get_last_boundary() const
    {
        return boundary_list.back();
    }

    uint64_t grapheme_map::get_floor_boundary(uint64_t position) const
    {
        auto found = upper_bound(boundary_list.begin(), boundary_list.end(), position);

        if(found == boundary_list.begin())
        {
            return get_first_boundary();
        }

        found--;
        return *found;
    }

    uint64_t grapheme_map::get_ceiling_boundary(uint64_t position) const
    {
        auto found = lower_bound(boundary_list.begin(), boundary_list.end(), position);
        return (found == boundary_list.end()) ? get_last_boundary() : (*found);
    }

    uint64_t grapheme_map::get_previous_boundary(uint64_t position) const
    {
        auto found = lower_bound(boundary_list.begin(), boundary_list.end(), position);

        if(found == boundary_list.begin())
        {
            return get_first_boundary();
        }

        found--;
        return *found;
    }

    uint64_t grapheme_map::get_next_boundary(uint64_t position) const
    {
        auto found = upper_bound(boundary_list.begin(), boundary_list.end(), position);
        return (found == boundary_list.end()) ? get_last_boundary() : (*found);
    }

    uint64_t grapheme_map::get_boundary_from_utf16(uint64_t position, bool trailing) const
    {
        position = min(position, utf16_offset_list.back());
        auto found = lower_bound(utf16_offset_list.begin(), utf16_offset_list.end(), position);
        uint64_t codepoint = static_cast<uint64_t>(distance(utf16_offset_list.begin(), found));

        if((found != utf16_offset_list.end()) && ((*found) != position))
        {
            codepoint = trailing ? codepoint : (codepoint - uint64_t{1});
        }

        return trailing ? get_ceiling_boundary(codepoint) : get_floor_boundary(codepoint);
    }
}