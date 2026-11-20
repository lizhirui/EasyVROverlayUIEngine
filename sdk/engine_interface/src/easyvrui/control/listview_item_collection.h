#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <memory>
#include <vector>

namespace easyvrui
{
    class listview;
    class listview_item;

    class listview_item_collection
    {
        private:
            friend class listview;
            friend class listview_item;
            listview &owner;
            std::vector<std::shared_ptr<listview_item>> item_list;

            explicit listview_item_collection(listview &owner);
            listview_item_collection(const listview_item_collection &) = delete;
            listview_item_collection &operator=(const listview_item_collection &) = delete;

        public:
            ENGINE_INTERFACE_API ~listview_item_collection();
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool contains(const listview_item &item) const;
            ENGINE_INTERFACE_API size_t get_index(const listview_item &item) const;
            ENGINE_INTERFACE_API const std::shared_ptr<listview_item> &operator[](size_t index) const;
            ENGINE_INTERFACE_API void add(std::shared_ptr<listview_item> item);
            ENGINE_INTERFACE_API void insert(size_t index, std::shared_ptr<listview_item> item);
            ENGINE_INTERFACE_API std::shared_ptr<listview_item> remove(size_t index);
            ENGINE_INTERFACE_API std::shared_ptr<listview_item> remove(listview_item &item);
            ENGINE_INTERFACE_API void assign(std::vector<std::shared_ptr<listview_item>> value);
            ENGINE_INTERFACE_API void clear();
    };
}