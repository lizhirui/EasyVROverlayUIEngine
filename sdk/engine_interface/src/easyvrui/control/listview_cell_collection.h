#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <string>
#include <vector>

namespace easyvrui
{
    class listview_item;

    class listview_cell_collection
    {
        private:
            friend class listview_item;
            listview_item &owner;
            std::vector<std::u32string> cell_list;

            listview_cell_collection(listview_item &owner, std::vector<std::u32string> value);
            listview_cell_collection(const listview_cell_collection &) = delete;
            listview_cell_collection &operator=(const listview_cell_collection &) = delete;

        public:
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool contains(const std::u32string &item) const;
            ENGINE_INTERFACE_API size_t get_index(const std::u32string &item) const;
            ENGINE_INTERFACE_API const std::u32string &operator[](size_t index) const;
            ENGINE_INTERFACE_API void set_cell(size_t index, const std::u32string &value);
            ENGINE_INTERFACE_API void add(std::u32string item);
            ENGINE_INTERFACE_API void insert(size_t index, std::u32string item);
            ENGINE_INTERFACE_API std::u32string remove(size_t index);
            ENGINE_INTERFACE_API std::u32string remove(const std::u32string &item);
            ENGINE_INTERFACE_API void assign(std::vector<std::u32string> value);
            ENGINE_INTERFACE_API void clear();
    };
}