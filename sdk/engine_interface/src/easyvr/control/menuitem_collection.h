#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace easyvr
{
    class menu_container;
    class menuitem;

    class menuitem_collection
    {
        private:
            menu_container *owner;
            std::vector<menuitem *> entry_list;
            std::unordered_map<std::u32string, menuitem *> name_map;
            std::unordered_map<menuitem *, std::shared_ptr<menuitem>> ownership;

        public:
            ENGINE_INTERFACE_API explicit menuitem_collection(menu_container &owner);
            ENGINE_INTERFACE_API ~menuitem_collection();
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool is_empty() const;
            ENGINE_INTERFACE_API bool contains(const menuitem &item) const;
            ENGINE_INTERFACE_API bool contains(const std::u32string &name) const;
            ENGINE_INTERFACE_API menuitem &get_item(size_t index) const;
            ENGINE_INTERFACE_API menuitem &get_item(const std::u32string &name) const;
            ENGINE_INTERFACE_API size_t get_index(const menuitem &item) const;
            ENGINE_INTERFACE_API const std::vector<menuitem *> &get_item_list() const;
            ENGINE_INTERFACE_API void insert(size_t index, menuitem &item);
            ENGINE_INTERFACE_API void insert(size_t index, std::shared_ptr<menuitem> item);
            ENGINE_INTERFACE_API void add(menuitem &item);
            ENGINE_INTERFACE_API void add(std::shared_ptr<menuitem> item);
            ENGINE_INTERFACE_API std::shared_ptr<menuitem> remove(size_t index);
            ENGINE_INTERFACE_API std::shared_ptr<menuitem> remove(menuitem &item);
            ENGINE_INTERFACE_API std::shared_ptr<menuitem> remove(const std::u32string &name);
            ENGINE_INTERFACE_API void clear();
            ENGINE_INTERFACE_API menuitem &operator[](size_t index) const;
            ENGINE_INTERFACE_API menuitem &operator[](const std::u32string &name) const;
    };
}