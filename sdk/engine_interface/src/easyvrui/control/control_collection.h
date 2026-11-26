#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace easyvrui
{
    using std::u32string;
    using std::unordered_map;
    using std::vector;
    class container_control;

    class control_collection
    {
        private:
            friend class control_access;
            container_control *owner;
            std::unordered_map<control *, std::shared_ptr<control>> ownership;
            vector<control *> entry_list;
            unordered_map<u32string, control *> name_map;

        protected:
            ENGINE_INTERFACE_API container_control &get_owner() const;
            ENGINE_INTERFACE_API void release_control_list() noexcept;
            ENGINE_INTERFACE_API virtual void notify_control_added(control &item, size_t index);
            ENGINE_INTERFACE_API virtual void notify_control_removed(control &item, size_t index, bool clearing);

        public:
            ENGINE_INTERFACE_API explicit control_collection(container_control &owner);
            control_collection(const control_collection &) = delete;
            control_collection &operator=(const control_collection &) = delete;
            ENGINE_INTERFACE_API virtual ~control_collection();
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool is_empty() const;
            ENGINE_INTERFACE_API bool contains(const control &item) const;
            ENGINE_INTERFACE_API bool contains(const u32string &name) const;
            ENGINE_INTERFACE_API control &get_control(size_t index) const;
            ENGINE_INTERFACE_API control &get_control(const u32string &name) const;
            ENGINE_INTERFACE_API size_t get_index(const control &item) const;
            ENGINE_INTERFACE_API const vector<control *> &get_item_list() const;
            ENGINE_INTERFACE_API virtual void insert(size_t index, control &item);
            ENGINE_INTERFACE_API virtual void insert(size_t index, std::shared_ptr<control> item);
            ENGINE_INTERFACE_API void add(control &item);
            ENGINE_INTERFACE_API void add(std::shared_ptr<control> item);
            ENGINE_INTERFACE_API virtual std::shared_ptr<control> remove(size_t index);
            ENGINE_INTERFACE_API std::shared_ptr<control> remove(control &item);
            ENGINE_INTERFACE_API std::shared_ptr<control> remove(const u32string &name);
            ENGINE_INTERFACE_API virtual void clear();
            ENGINE_INTERFACE_API control &operator[](size_t index) const;
            ENGINE_INTERFACE_API control &operator[](const u32string &name) const;
    };
}