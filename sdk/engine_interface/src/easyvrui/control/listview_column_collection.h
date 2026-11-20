#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace easyvrui
{
    class listview;
    class listview_column;

    class listview_column_collection
    {
        private:
            friend class listview;
            friend class listview_column;
            listview &owner;
            std::vector<std::shared_ptr<listview_column>> item_list;

            explicit listview_column_collection(listview &owner);
            listview_column_collection(const listview_column_collection &) = delete;
            listview_column_collection &operator=(const listview_column_collection &) = delete;
            void validate_width(const listview_column &item, uint64_t value) const;

        public:
            ENGINE_INTERFACE_API ~listview_column_collection();
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool contains(const listview_column &item) const;
            ENGINE_INTERFACE_API size_t get_index(const listview_column &item) const;
            ENGINE_INTERFACE_API const std::shared_ptr<listview_column> &operator[](size_t index) const;
            ENGINE_INTERFACE_API void add(std::shared_ptr<listview_column> item);
            ENGINE_INTERFACE_API void insert(size_t index, std::shared_ptr<listview_column> item);
            ENGINE_INTERFACE_API std::shared_ptr<listview_column> remove(size_t index);
            ENGINE_INTERFACE_API std::shared_ptr<listview_column> remove(listview_column &item);
            ENGINE_INTERFACE_API void assign(std::vector<std::shared_ptr<listview_column>> value);
            ENGINE_INTERFACE_API void clear();
    };
}