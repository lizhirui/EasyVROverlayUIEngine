#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <string>
#include <vector>

namespace easyvrui
{
    using std::u32string;
    using std::vector;
    class item_control;

    class item_collection
    {
        private:
            item_control *owner;
            vector<u32string> value_list;

            void notify_changed(const vector<u32string> &previous);

        public:
            ENGINE_INTERFACE_API explicit item_collection(item_control &owner);
            item_collection(const item_collection &) = delete;
            item_collection &operator=(const item_collection &) = delete;
            ENGINE_INTERFACE_API void add(const u32string &item);
            ENGINE_INTERFACE_API void insert(size_t index, const u32string &item);
            ENGINE_INTERFACE_API u32string remove(size_t index);
            ENGINE_INTERFACE_API u32string remove(const u32string &item);
            ENGINE_INTERFACE_API void clear();
            ENGINE_INTERFACE_API void assign(const vector<u32string> &item_list);
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool is_empty() const;
            ENGINE_INTERFACE_API bool contains(const u32string &item) const;
            ENGINE_INTERFACE_API const u32string &get_item(size_t index) const;
            ENGINE_INTERFACE_API const u32string &operator[](size_t index) const;
            ENGINE_INTERFACE_API size_t get_index(const u32string &item) const;
            ENGINE_INTERFACE_API const vector<u32string> &get_item_list() const;
    };
}