#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

class text_engine
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        ENGINE_INTERFACE_API text_engine();
        text_engine(const text_engine &) = delete;
        ENGINE_INTERFACE_API ~text_engine();
        text_engine &operator=(const text_engine &) = delete;
        ENGINE_INTERFACE_API double measure(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic);
        ENGINE_INTERFACE_API uint64_t get_text_index(std::u32string_view text, std::u32string_view family, uint64_t size, bool bold, bool italic, double x);
        ENGINE_INTERFACE_API std::vector<uint64_t> get_grapheme_boundary_list(std::u32string_view text);
};