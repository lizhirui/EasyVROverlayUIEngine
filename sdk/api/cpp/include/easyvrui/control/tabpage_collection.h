#pragma once

#include "engine_interface_api.h"
#include "control_collection.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace easyvrui
{
    using std::u32string;
    class tabpage;
    class tabcontrol;

    class tabpage_collection : public control_collection
    {
        private:
            void notify_selection_changed(int64_t previous, int64_t next, bool page_changed = false);

        protected:
            ENGINE_INTERFACE_API void notify_control_added(control &item, size_t index) override;
            ENGINE_INTERFACE_API void notify_control_removed(control &item, size_t index, bool clearing) override;

        public:
            ENGINE_INTERFACE_API explicit tabpage_collection(tabcontrol &owner);
            ENGINE_INTERFACE_API ~tabpage_collection() override;
            ENGINE_INTERFACE_API tabpage &get_page(size_t index) const;
            ENGINE_INTERFACE_API tabpage &get_page(const u32string &name) const;
            ENGINE_INTERFACE_API void insert(size_t index, control &page) override;
            ENGINE_INTERFACE_API void insert(size_t index, std::shared_ptr<control> page) override;
            using control_collection::remove;

            ENGINE_INTERFACE_API std::shared_ptr<control> remove(size_t index) override;
            ENGINE_INTERFACE_API void clear() override;
            ENGINE_INTERFACE_API tabpage &operator[](size_t index) const;
            ENGINE_INTERFACE_API tabpage &operator[](const u32string &name) const;
    };
}