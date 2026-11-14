#pragma once

#include "toolbar_button.h"
#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace easyvr
{
    class toolbar;

    class toolbar_button_collection
    {
        private:
            friend class toolbar;
            toolbar *owner;
            std::vector<std::shared_ptr<toolbar_button>> entry_list;
            std::unordered_map<std::u32string, toolbar_button *> name_map;

            ENGINE_INTERFACE_API explicit toolbar_button_collection(toolbar &owner);

        public:
            toolbar_button_collection(const toolbar_button_collection &) = delete;
            ENGINE_INTERFACE_API ~toolbar_button_collection();
            toolbar_button_collection &operator=(const toolbar_button_collection &) = delete;
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool is_empty() const;
            ENGINE_INTERFACE_API bool contains(const toolbar_button &item) const;
            ENGINE_INTERFACE_API bool contains(const std::u32string &name) const;
            ENGINE_INTERFACE_API toolbar_button &get_item(size_t index) const;
            ENGINE_INTERFACE_API toolbar_button &get_item(const std::u32string &name) const;
            ENGINE_INTERFACE_API size_t get_index(const toolbar_button &item) const;
            ENGINE_INTERFACE_API std::vector<toolbar_button *> get_item_list() const;
            ENGINE_INTERFACE_API void insert(size_t index, std::shared_ptr<toolbar_button> item);
            ENGINE_INTERFACE_API toolbar_button &insert(size_t index, const std::u32string &name);
            ENGINE_INTERFACE_API void add(std::shared_ptr<toolbar_button> item);
            ENGINE_INTERFACE_API toolbar_button &add(const std::u32string &name);
            ENGINE_INTERFACE_API std::shared_ptr<toolbar_button> remove(size_t index);
            ENGINE_INTERFACE_API std::shared_ptr<toolbar_button> remove(toolbar_button &item);
            ENGINE_INTERFACE_API std::shared_ptr<toolbar_button> remove(const std::u32string &name);
            ENGINE_INTERFACE_API void clear();
            ENGINE_INTERFACE_API toolbar_button &operator[](size_t index) const;
            ENGINE_INTERFACE_API toolbar_button &operator[](const std::u32string &name) const;
    };
}