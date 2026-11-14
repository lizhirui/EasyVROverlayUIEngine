#pragma once

#include "engine_interface_api.h"
#include "item_collection.h"
#include "selection_control.h"
#include "render/render_style.h"
#include "event/event_container.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace easyvr
{
    using std::optional;
    using std::u32string;
    using std::vector;
    struct render_rectangle_t;
    class render_context;

    class item_control : public selection_control
    {
        private:
            friend class ui_runtime;
            friend class control_access;
            static constexpr int64_t NO_SELECTION_INDEX = -1;

        protected:
            int64_t selected_index = NO_SELECTION_INDEX;
            uint64_t scroll_offset = 0u;
            uint64_t row_height = render_style::DEFAULT_ROW_HEIGHT;
            friend class item_collection;

            ENGINE_INTERFACE_API virtual uint64_t get_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void set_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API item_control(const u32string &name, const u32string &type);
            ENGINE_INTERFACE_API virtual uint64_t get_maximum_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void handle_item_list_changed();
            ENGINE_INTERFACE_API virtual void render_item_list(render_context &context, const render_rectangle_t &rectangle) const;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void process_change_completed(const property_container &previous, const property_container &current) override;

        public:
            item_collection item_list;
            event_container<event_data_t &> on_item_list_changed;
            event_container<event_data_t &> on_selection_changed;
            event_container<event_data_t &> on_selected_index_changed;
            event_container<event_data_t &> on_scroll_offset_changed;
            event_container<event_data_t &> on_row_height_changed;

            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const vector<u32string> &get_item_list() const;
            ENGINE_INTERFACE_API virtual void set_item_list(const vector<u32string> &value);
            ENGINE_INTERFACE_API virtual int64_t get_selected_index() const;
            ENGINE_INTERFACE_API virtual void set_selected_index(int64_t value);
            ENGINE_INTERFACE_API void clear_selection() override;
            ENGINE_INTERFACE_API virtual u32string get_selected_item() const;
            ENGINE_INTERFACE_API virtual uint64_t get_row_height() const;
            ENGINE_INTERFACE_API virtual void set_row_height(uint64_t value);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"item_list", &item_control::get_item_list, &item_control::set_item_list);
                callback(U"selected_index", &item_control::get_selected_index, &item_control::set_selected_index);
                callback(U"selected_item", &item_control::get_selected_item, nullptr);
                callback(U"scroll_offset", &item_control::get_scroll_offset, &item_control::set_scroll_offset);
                callback(U"row_height", &item_control::get_row_height, &item_control::set_row_height);
            }
    };
}