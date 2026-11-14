#pragma once

#include "container_control.h"
#include "menuitem_collection.h"

namespace easyvr
{
    class menubar;

    class menu_container : public container_control
    {
        private:
            friend class menuitem_collection;

            void notify_menu_changed();

        protected:
            ENGINE_INTERFACE_API menu_container(const std::u32string &name, const std::u32string &type);
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            menuitem_collection item_list;
            event_container<event_data_t &> on_item_added;
            event_container<event_data_t &> on_item_removed;

            ENGINE_INTERFACE_API virtual menubar *get_menubar() const;
            ENGINE_INTERFACE_API std::vector<control *> get_child_list() const override;
            ENGINE_INTERFACE_API std::vector<control *> get_active_child_list() const override;
            ENGINE_INTERFACE_API bool contains_child(const control &child) const override;
            ENGINE_INTERFACE_API bool contains_child(const std::u32string &name) const override;
            ENGINE_INTERFACE_API size_t get_child_count() const override;
            ENGINE_INTERFACE_API control &get_child(size_t index) const override;
            ENGINE_INTERFACE_API control &get_child(const std::u32string &name) const override;
            ENGINE_INTERFACE_API size_t get_child_index(const control &child) const override;
            ENGINE_INTERFACE_API void insert_child(size_t index, control &child, const std::u32string &text) override;
            ENGINE_INTERFACE_API void insert_child(size_t index, std::shared_ptr<control> child, const std::u32string &text) override;
            ENGINE_INTERFACE_API std::shared_ptr<control> remove_child(control &child) override;
            ENGINE_INTERFACE_API void clear_child_list() override;
            ENGINE_INTERFACE_API void set_child_text(control &child, const std::u32string &text) override;
            ENGINE_INTERFACE_API const std::u32string &get_child_collection_name() const override;
            ENGINE_INTERFACE_API const std::u32string &get_child_reference_name() const override;
            ENGINE_INTERFACE_API std::optional<std::u32string> get_child_text(const control &child) const override;
            ENGINE_INTERFACE_API bool is_child_active(const control &child) const override;
    };
}