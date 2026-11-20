#pragma once

#include "engine_interface_api.h"
#include "listview_cell_collection.h"
#include <memory>
#include <string>
#include <vector>

class drawing_image;

namespace easyvrui
{
    class listview_item_collection;

    class listview_item
    {
        private:
            friend class listview_cell_collection;
            friend class listview_item_collection;
            listview_item_collection *owner = nullptr;
            listview_cell_collection cell_list;
            std::shared_ptr<const drawing_image> icon;
            std::u32string tag;

            void notify_changed();
            listview_item(const listview_item &) = delete;
            listview_item &operator=(const listview_item &) = delete;

        public:
            ENGINE_INTERFACE_API explicit listview_item(std::vector<std::u32string> cell_list = {}, std::shared_ptr<const drawing_image> icon = {}, std::u32string tag = {});
            ENGINE_INTERFACE_API listview_cell_collection &get_cell_list();
            ENGINE_INTERFACE_API const listview_cell_collection &get_cell_list() const;
            ENGINE_INTERFACE_API const std::shared_ptr<const drawing_image> &get_icon() const;
            ENGINE_INTERFACE_API void set_icon(std::shared_ptr<const drawing_image> value);
            ENGINE_INTERFACE_API const std::u32string &get_tag() const;
            ENGINE_INTERFACE_API void set_tag(const std::u32string &value);
    };
}