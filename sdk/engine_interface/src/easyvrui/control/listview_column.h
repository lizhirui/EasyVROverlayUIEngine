#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <string>

namespace easyvrui
{
    class listview_column_collection;

    class listview_column
    {
        private:
            friend class listview_column_collection;
            listview_column_collection *owner = nullptr;
            std::u32string text;
            uint64_t width;

            listview_column(const listview_column &) = delete;
            listview_column &operator=(const listview_column &) = delete;

        public:
            static constexpr uint64_t DEFAULT_WIDTH = 100u;

            ENGINE_INTERFACE_API explicit listview_column(std::u32string text = {}, uint64_t width = DEFAULT_WIDTH);
            ENGINE_INTERFACE_API const std::u32string &get_text() const;
            ENGINE_INTERFACE_API void set_text(const std::u32string &value);
            ENGINE_INTERFACE_API uint64_t get_width() const;
            ENGINE_INTERFACE_API void set_width(uint64_t value);
    };
}