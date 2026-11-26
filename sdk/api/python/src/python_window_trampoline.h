#pragma once

#include "easyvrui/control/menubar.h"
#include "python_container_trampoline.h"
#include "easyvrui/control/window.h"
#include "easyvrui/control/menu_container.h"
#include "easyvrui/control/tabcontrol.h"
#include "drawing_image.h"
#include <pybind11/pybind11.h>
#include <pybind11/functional.h>
#include <pybind11/stl.h>
#include <pybind11/trampoline_self_life_support.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

template <typename base_type = easyvrui::window>
class python_window_trampoline : public python_container_trampoline<base_type>
{
    private:
        mutable std::shared_ptr<easyvrui::menubar> get_menu_override_value{};
        mutable std::u32string get_title_override_value{};
        mutable easyvrui::font_t get_title_font_override_value{};
        mutable std::shared_ptr<const drawing_image> get_icon_override_value{};
        mutable easyvrui::vec3_t get_position_override_value{};
        mutable easyvrui::vec3_t get_rotation_override_value{};
        mutable std::set<easyvrui::reference_object_t> get_tracking_mode_set_override_value{};

    protected:
        void refresh_layout() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "refresh_layout");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::refresh_layout();
        }

        void validate_control(const easyvrui::control &item) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "validate_control");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item));
                return;
            }

            base_type::validate_control(item);
        }

        void notify_control_added(easyvrui::control &item, std::size_t index) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_added");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item), this->convert_override_argument(index));
                return;
            }

            base_type::notify_control_added(item, index);
        }

        void notify_control_removed(easyvrui::control &item, std::size_t index) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_removed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item), this->convert_override_argument(index));
                return;
            }

            base_type::notify_control_removed(item, index);
        }

        void notify_control_list_cleared() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_list_cleared");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::notify_control_list_cleared();
        }

        easyvrui::render_rectangle_t get_menu_rectangle() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_menu_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::render_rectangle_t>(python_override_callback());
            }

            return base_type::get_menu_rectangle();
        }

        void render_window_frame(easyvrui::render_context &context, bool spatial_handle) const override
        {
            if(!this->invoke_render("render_window_frame", context, spatial_handle))
            {
                base_type::render_window_frame(context, spatial_handle);
            }
        }

        std::optional<easyvrui::rectangle_t> get_managed_control_rectangle(const easyvrui::control &item, const easyvrui::rectangle_t &rectangle) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_managed_control_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::optional<easyvrui::rectangle_t>>(python_override_callback(this->convert_override_argument(item), this->convert_override_argument(rectangle)));
            }

            return base_type::get_managed_control_rectangle(item, rectangle);
        }

        double get_content_top() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_content_top");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<double>(python_override_callback());
            }

            return base_type::get_content_top();
        }

        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_container_trampoline<base_type>::python_container_trampoline;

        const std::shared_ptr<easyvrui::menubar> &get_retained_menu_override() const
        {
            return get_menu_override_value;
        }

        const std::shared_ptr<easyvrui::menubar> &get_menu() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_menu");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_menu_override_value = this->template convert_override_value<std::shared_ptr<easyvrui::menubar>>(python_override_result);
                return get_menu_override_value;
            }

            return base_type::get_menu();
        }

        void set_menu(std::shared_ptr<easyvrui::menubar> value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_menu");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_menu(value);
        }

        void set_visible(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_visible(value);
        }

        const std::u32string &get_title() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_title");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_title_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_title_override_value;
            }

            return base_type::get_title();
        }

        void set_title(const std::u32string &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_title");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_title(value);
        }

        uint32_t get_title_foreground_color() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_title_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint32_t>(python_override_callback());
            }

            return base_type::get_title_foreground_color();
        }

        void set_title_foreground_color(uint32_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_title_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_title_foreground_color(value);
        }

        uint32_t get_title_background_color() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_title_background_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint32_t>(python_override_callback());
            }

            return base_type::get_title_background_color();
        }

        void set_title_background_color(uint32_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_title_background_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_title_background_color(value);
        }

        const easyvrui::font_t &get_title_font() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_title_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_title_font_override_value = this->template convert_override_value<easyvrui::font_t>(python_override_result);
                return get_title_font_override_value;
            }

            return base_type::get_title_font();
        }

        void set_title_font(const easyvrui::font_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_title_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_title_font(value);
        }

        const std::shared_ptr<const drawing_image> &get_icon() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_icon");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_icon_override_value = this->template convert_override_value<std::shared_ptr<const drawing_image>>(python_override_result);
                return get_icon_override_value;
            }

            return base_type::get_icon();
        }

        void set_icon(std::shared_ptr<const drawing_image> value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_icon");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_icon(value);
        }

        double get_physical_scale() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_physical_scale");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<double>(python_override_callback());
            }

            return base_type::get_physical_scale();
        }

        void set_physical_scale(double value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_physical_scale");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_physical_scale(value);
        }

        double get_curvature() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_curvature");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<double>(python_override_callback());
            }

            return base_type::get_curvature();
        }

        void set_curvature(double value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_curvature");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_curvature(value);
        }

        easyvrui::startup_position_t get_startup_position() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_startup_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::startup_position_t>(python_override_callback());
            }

            return base_type::get_startup_position();
        }

        void set_startup_position(easyvrui::startup_position_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_startup_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_startup_position(value);
        }

        const easyvrui::vec3_t &get_position() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_position_override_value = this->template convert_override_value<easyvrui::vec3_t>(python_override_result);
                return get_position_override_value;
            }

            return base_type::get_position();
        }

        void set_position(const easyvrui::vec3_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_position(value);
        }

        const easyvrui::vec3_t &get_rotation() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_rotation");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_rotation_override_value = this->template convert_override_value<easyvrui::vec3_t>(python_override_result);
                return get_rotation_override_value;
            }

            return base_type::get_rotation();
        }

        void set_rotation(const easyvrui::vec3_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_rotation");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_rotation(value);
        }

        easyvrui::reference_object_t get_reference_object() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_reference_object");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                return this->template convert_override_value<easyvrui::reference_object_t>(python_override_result);
            }

            return base_type::get_reference_object();
        }

        void set_reference_object(easyvrui::reference_object_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_reference_object");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_reference_object(value);
        }

        bool get_show_title_bar() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_show_title_bar");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_show_title_bar();
        }

        void set_show_title_bar(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_show_title_bar");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_show_title_bar(value);
        }

        bool get_show_border() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_show_border");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_show_border();
        }

        void set_show_border(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_show_border");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_show_border(value);
        }

        const std::set<easyvrui::reference_object_t> &get_tracking_mode_set() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_tracking_mode_set");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_tracking_mode_set_override_value = this->template convert_override_value<std::set<easyvrui::reference_object_t>>(python_override_result);
                return get_tracking_mode_set_override_value;
            }

            return base_type::get_tracking_mode_set();
        }

        void set_tracking_mode_set(const std::set<easyvrui::reference_object_t> &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_tracking_mode_set");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_tracking_mode_set(value);
        }

        bool get_show_close_button() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_show_close_button");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_show_close_button();
        }

        void set_show_close_button(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_show_close_button");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_show_close_button(value);
        }

        bool get_movable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_movable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_movable();
        }

        void set_movable(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_movable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_movable(value);
        }

        bool get_rotatable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_rotatable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_rotatable();
        }

        void set_rotatable(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_rotatable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_rotatable(value);
        }

        bool get_resizable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_resizable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_resizable();
        }

        void set_resizable(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_resizable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_resizable(value);
        }

        bool get_scalable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_scalable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_scalable();
        }

        void set_scalable(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_scalable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_scalable(value);
        }

        bool get_curvature_adjustable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_curvature_adjustable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_curvature_adjustable();
        }

        void set_curvature_adjustable(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_curvature_adjustable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_curvature_adjustable(value);
        }

        double get_physical_width() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_physical_width");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<double>(python_override_callback());
            }

            return base_type::get_physical_width();
        }

        double get_physical_height() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_physical_height");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<double>(python_override_callback());
            }

            return base_type::get_physical_height();
        }

        void show() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "show");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::show();
        }

        void hide() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "hide");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::hide();
        }

        bool close(bool force) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "close");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(force)));
            }

            return base_type::close(force);
        }

        void activate() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "activate");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::activate();
        }

        easyvrui::dialog_result_t show_dialog(easyvrui::window &owner_window) override
        {
            {
                auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "show_dialog");
                const auto &python_override_callback = python_override_guard.get_callback();

                if(python_override_callback)
                {
                    return this->template convert_override_value<easyvrui::dialog_result_t>(python_override_callback(this->convert_override_argument(owner_window)));
                }
            }

            return base_type::show_dialog(owner_window);
        }

        bool get_loaded() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_loaded");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_loaded();
        }

        bool get_closed() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_closed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_closed();
        }

        easyvrui::dialog_result_t get_dialog_result() const override
        {
            PYBIND11_OVERRIDE(easyvrui::dialog_result_t, base_type, get_dialog_result);
        }

        void set_dialog_result(easyvrui::dialog_result_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_dialog_result, value);
        }

        void set_rect(const easyvrui::rectangle_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_rect");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_rect(value);
        }

        void set_size(uint64_t width, uint64_t height) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_size");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(width), this->convert_override_argument(height));
                return;
            }

            base_type::set_size(width, height);
        }

        void reparent(easyvrui::reference_object_t reference, bool keep_world) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "reparent");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(reference), this->convert_override_argument(keep_world));
                return;
            }

            base_type::reparent(reference, keep_world);
        }

        std::optional<easyvrui::pose_t> get_world_transform() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_world_transform");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::optional<easyvrui::pose_t>>(python_override_callback());
            }

            return base_type::get_world_transform();
        }

        bool get_auxiliary() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_auxiliary");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_auxiliary();
        }

        void set_auxiliary(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_auxiliary");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_auxiliary(value);
        }

        bool center_at_view(double distance) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "center_at_view");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(distance)));
            }

            return base_type::center_at_view(distance);
        }

        easyvrui::render_rectangle_t get_menu_area_rectangle() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_menu_area_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::render_rectangle_t>(python_override_callback());
            }

            return base_type::get_menu_area_rectangle();
        }

        void call_base_refresh_layout()
        {
            base_type::refresh_layout();
        }

        void call_base_validate_control(const easyvrui::control &item) const
        {
            base_type::validate_control(item);
        }

        void call_base_notify_control_added(easyvrui::control &item, std::size_t index)
        {
            base_type::notify_control_added(item, index);
        }

        void call_base_notify_control_removed(easyvrui::control &item, std::size_t index)
        {
            base_type::notify_control_removed(item, index);
        }

        void call_base_notify_control_list_cleared()
        {
            base_type::notify_control_list_cleared();
        }

        easyvrui::render_rectangle_t call_base_get_menu_rectangle() const
        {
            return base_type::get_menu_rectangle();
        }

        easyvrui::render_rectangle_t call_base_get_client_rectangle() const
        {
            return base_type::get_client_rectangle();
        }

        void call_base_render_window_frame(easyvrui::render_context &context, bool spatial_handle) const
        {
            base_type::render_window_frame(context, spatial_handle);
        }

        std::optional<easyvrui::rectangle_t> call_base_get_managed_control_rectangle(const easyvrui::control &item, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_managed_control_rectangle(item, rectangle);
        }

        double call_base_get_content_top() const
        {
            return base_type::get_content_top();
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};