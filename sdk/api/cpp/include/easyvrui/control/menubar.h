#pragma once

#include "menu_container.h"
#include "render/render_context.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace easyvrui
{
    class menuitem;

    class menubar : public menu_container
    {
        private:
            friend class window;
            friend class ui_runtime;
            friend class menu_container;
            friend class control_access;

            struct row_t
            {
                std::shared_ptr<menuitem> item;
                render_rectangle_t rectangle;
                bool header = false;
            };

            struct popup_t
            {
                std::shared_ptr<menuitem> item;
                render_rectangle_t rectangle;
            };

            struct layout_t
            {
                std::vector<row_t> row_list;
                std::vector<popup_t> popup_list;
            };

            static constexpr double TEXT_PADDING = 8.0;
            static constexpr double ICON_EXTENT = 24.0;
            static constexpr double MINIMUM_POPUP_WIDTH = 160.0;
            static constexpr double SEPARATOR_HEIGHT = 8.0;
            font_t font;
            uint64_t row_height = 32u;
            bool menu_mode = false;
            bool keyboard_navigation = false;
            uint64_t highlighted = 0u;
            uint64_t previous_focus = 0u;
            uint64_t revision = 0u;
            std::vector<uint64_t> open_path;
            std::unordered_map<uint64_t, std::shared_ptr<menuitem>> opened_item_map;
            std::unordered_map<uint64_t, size_t> first_visible_map;
            mutable std::shared_ptr<const layout_t> layout_cache;
            mutable uint64_t layout_revision = 0u;
            mutable std::array<double, 8u> layout_rectangle{};

            std::shared_ptr<menuitem> get_item_by_id(uint64_t id) const;
            std::vector<std::shared_ptr<menuitem>> get_visible_item_list(const menu_container &owner, bool selectable) const;
            bool get_is_available(const menuitem &item) const;
            std::u32string get_label(const std::u32string &text) const;
            std::u32string get_normalized_key(const std::u32string &key) const;
            char32_t get_mnemonic(const std::u32string &text) const;
            size_t get_mnemonic_index(const std::u32string &text) const;
            bool get_shortcut_matches(const std::u32string &shortcut, const std::u32string &key, bool shift, bool ctrl, bool alt, bool meta) const;
            double get_text_width(const std::u32string &text) const;
            std::shared_ptr<const layout_t> get_layout() const;
            layout_t calculate_layout(const render_rectangle_t &body, const render_rectangle_t &rectangle) const;
            const menu_container *get_scroll_container(double left, double top) const;
            bool can_scroll_item_list(double left, double top, double direction) const;
            void scroll_item_list(double left, double top, int32_t step);
            bool begin_menu();
            void select_item(menuitem &item);
            void open_item(menuitem &item, bool select_first);
            void close_branch(size_t depth);
            void render_row(render_context &context, const row_t &row) const;

        protected:
            ENGINE_INTERFACE_API virtual render_rectangle_t get_item_rectangle(const menuitem &item) const;
            ENGINE_INTERFACE_API virtual render_rectangle_t get_popup_rectangle(const menuitem &item) const;
            ENGINE_INTERFACE_API virtual menuitem *get_item_at(double left, double top) const;
            ENGINE_INTERFACE_API virtual bool contains_point(double left, double top) const;
            ENGINE_INTERFACE_API virtual void invoke_item(menuitem &item);
            ENGINE_INTERFACE_API virtual void hover_item(menuitem &item);
            ENGINE_INTERFACE_API virtual bool handle_key(const std::u32string &key, bool shift = false, bool ctrl = false, bool alt = false, bool meta = false);
            ENGINE_INTERFACE_API virtual void notify_structure_changed();
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_args_t> on_font_changed;
            event_container<event_args_t> on_row_height_changed;
            event_container<event_args_t> on_opening;
            event_container<event_args_t> on_closed;

            ENGINE_INTERFACE_API explicit menubar(const std::u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const font_t &get_font() const;
            ENGINE_INTERFACE_API virtual void set_font(const font_t &value);
            ENGINE_INTERFACE_API virtual uint64_t get_row_height() const;
            ENGINE_INTERFACE_API virtual void set_row_height(uint64_t value);
            ENGINE_INTERFACE_API virtual bool get_is_open() const;
            ENGINE_INTERFACE_API virtual bool get_is_submenu_open(const menuitem &item) const;
            ENGINE_INTERFACE_API virtual void open();
            ENGINE_INTERFACE_API virtual void close(bool restore_focus = true);
            ENGINE_INTERFACE_API void set_visible(bool value) override;
            ENGINE_INTERFACE_API void set_enabled(bool value) override;
    };
}