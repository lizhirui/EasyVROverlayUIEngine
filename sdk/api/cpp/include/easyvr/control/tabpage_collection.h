#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace easyvr
{
    using std::u32string;
    using std::unordered_map;
    using std::vector;
    class tabpage;
    class tabcontrol;

    struct tabpage_entry_t
    {
        tabpage *page = nullptr;
        u32string text;
    };

    class tabpage_collection
    {
        private:
            tabcontrol *owner;
            std::unordered_map<tabpage *, std::shared_ptr<tabpage>> ownership;
            vector<tabpage_entry_t> entry_list;
            unordered_map<u32string, tabpage *> name_map;

        public:
            ENGINE_INTERFACE_API explicit tabpage_collection(tabcontrol &owner);
            ENGINE_INTERFACE_API ~tabpage_collection();
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool is_empty() const;
            ENGINE_INTERFACE_API bool contains(const tabpage &page) const;
            ENGINE_INTERFACE_API bool contains(const u32string &name) const;
            ENGINE_INTERFACE_API tabpage &get_page(size_t index) const;
            ENGINE_INTERFACE_API tabpage &get_page(const u32string &name) const;
            ENGINE_INTERFACE_API size_t get_index(const tabpage &page) const;
            ENGINE_INTERFACE_API const u32string &get_text(size_t index) const;
            ENGINE_INTERFACE_API const u32string &get_text(const tabpage &page) const;
            ENGINE_INTERFACE_API const vector<tabpage_entry_t> &get_item_list() const;
            ENGINE_INTERFACE_API void insert(size_t index, tabpage &page, const u32string &text);
            ENGINE_INTERFACE_API void insert(size_t index, std::shared_ptr<tabpage> page, const u32string &text);
            ENGINE_INTERFACE_API void add(tabpage &page, const u32string &text);
            ENGINE_INTERFACE_API void add(std::shared_ptr<tabpage> page, const u32string &text);
            ENGINE_INTERFACE_API std::shared_ptr<tabpage> remove(size_t index);
            ENGINE_INTERFACE_API std::shared_ptr<tabpage> remove(tabpage &page);
            ENGINE_INTERFACE_API std::shared_ptr<tabpage> remove(const u32string &name);
            ENGINE_INTERFACE_API void clear();
            ENGINE_INTERFACE_API void set_text(size_t index, const u32string &text);
            ENGINE_INTERFACE_API void set_text(tabpage &page, const u32string &text);
            ENGINE_INTERFACE_API tabpage &operator[](size_t index) const;
            ENGINE_INTERFACE_API tabpage &operator[](const u32string &name) const;
    };
}