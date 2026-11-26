#pragma once

#include "engine_interface_api.h"
#include "container_control.h"
#include "reference_object.h"
#include "common/value.h"
#include "geometry/vec3.h"
#include "geometry/quat.h"
#include "geometry/pose.h"
#include "render/render_style.h"
#include "event/event_container.h"
#include "dialog/dialog_result.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>

class drawing_image;

namespace easyvrui
{
    using std::u32string;
    class ui_runtime;
    class menubar;
    struct render_rectangle_t;

    enum class startup_position_t
    {
        none,
        center
    };

    class window : public container_control
    {
        private:
            friend class control_access;
            friend class hover_tip;
            friend class command_renderer;
            quat_t orientation;
            uint64_t owner = 0u;
            uint64_t startup_owner = 0u;
            dialog_result_t dialog_result = dialog_result_t::none;
            bool closed = false;
            bool loaded = false;
            bool dialog = false;
            bool closing = false;
            bool internal = false;
            bool tracked = true;
            bool physical_scale_configured = false;
            bool startup_position_applied = false;
            bool tracking_popup_open = false;
            bool show_border = true;
            bool rotatable = true;
            std::shared_ptr<menubar> menu;
            uint64_t menu_revision = 0u;
            static constexpr std::array<reference_object_t, 5u> TRACKING_ORDER{reference_object_t::world, reference_object_t::body, reference_object_t::left, reference_object_t::right, reference_object_t::head};
            static constexpr std::size_t ROTATION_HANDLE_COUNT = 8u;
            static constexpr std::size_t ROTATION_HANDLE_OPPOSITE_OFFSET = ROTATION_HANDLE_COUNT / 2u;
            static constexpr double FRAME_THICKNESS = 20.0;
            static constexpr double HANDLE_LENGTH = 80.0;
            static constexpr double BAR_GAP = 8.0;
            static constexpr uint64_t ROTATION_HANDLE_MINIMUM_SIZE = 96u;
            static constexpr double ROTATION_AXIS_LABEL_WIDTH = 52.0;
            static constexpr double ROTATION_AXIS_LABEL_HEIGHT = 24.0;
            static constexpr double ROTATION_AXIS_LABEL_INSET = 16.0;
            static constexpr uint64_t ROTATION_AXIS_LABEL_FONT_SIZE = 14u;
            static constexpr std::array<vec3_t, ROTATION_HANDLE_COUNT> ROTATION_HANDLE_DIRECTION_LIST{vec3_t{0.0, 1.0, 0.0}, vec3_t{1.0, 1.0, 0.0}, vec3_t{1.0, 0.0, 0.0}, vec3_t{1.0, -1.0, 0.0}, vec3_t{0.0, -1.0, 0.0}, vec3_t{-1.0, -1.0, 0.0}, vec3_t{-1.0, 0.0, 0.0}, vec3_t{-1.0, 1.0, 0.0}};
            friend class ui_runtime;
            friend class menubar;

            double get_title_bottom() const;
            void notify_menu_changed(const std::shared_ptr<menubar> &previous);
            void set_orientation(const quat_t &value);
            void set_transform(const pose_t &value);
            double get_rotation_frame_thickness() const;
            uint64_t get_menu_height() const;
            rectangle_t get_surface_rectangle(const rectangle_t &client, bool framed, bool titled, uint64_t menu_height) const;
            rectangle_t get_surface_rectangle() const;
            void validate_surface_size(const rectangle_t &surface, double scale) const;
            void validate_menu_height(uint64_t value) const;
            render_rectangle_t get_body_rectangle() const;
            render_rectangle_t get_close_button_rectangle() const;
            render_rectangle_t get_rotation_handle_rectangle(std::size_t index) const;
            std::optional<std::size_t> get_rotation_handle_at(double left, double top) const;
            vec3_t get_rotation_axis(std::size_t first, std::size_t second) const;
            void render_rotation_handle(render_context &context) const;
            render_rectangle_t get_tracking_button_rectangle() const;
            render_rectangle_t get_tracking_popup_rectangle() const;
            std::optional<reference_object_t> get_tracking_mode_at(double left, double top) const;
            std::set<reference_object_t> get_available_tracking_mode_set() const;
            void close_tracking_popup();
            void render_tracking_popup(render_context &context) const;
            render_rectangle_t get_corner_handle_rectangle(bool right) const;
            bool is_corner_handle_at(bool right, double left, double top) const;
            void render_corner_handle(render_context &context, bool right) const;

        protected:
            u32string title;
            uint32_t title_foreground_color = render_style::SELECTED_TEXT_FOREGROUND_COLOR;
            uint32_t title_background_color = render_style::WINDOW_TITLE_BACKGROUND_COLOR;
            font_t title_font;
            std::shared_ptr<const drawing_image> icon;
            double physical_scale = render_style::DEFAULT_PHYSICAL_SCALE;
            double curvature = 0.0;
            startup_position_t startup_position = startup_position_t::center;
            vec3_t position;
            vec3_t rotation;
            reference_object_t reference_object = reference_object_t::world;
            bool show_title_bar = true;
            std::set<reference_object_t> tracking_mode_set{reference_object_t::world, reference_object_t::body, reference_object_t::left, reference_object_t::right, reference_object_t::head};
            bool show_close_button = true;
            bool movable = true;
            bool resizable = true;
            bool scalable = true;
            bool curvature_adjustable = true;

            ENGINE_INTERFACE_API virtual render_rectangle_t get_menu_area_rectangle() const;
            ENGINE_INTERFACE_API render_rectangle_t get_client_rectangle() const;
            ENGINE_INTERFACE_API void refresh_layout() override;
            ENGINE_INTERFACE_API void validate_control(const control &item) const override;
            ENGINE_INTERFACE_API void notify_control_added(control &item, size_t index) override;
            ENGINE_INTERFACE_API void notify_control_removed(control &item, size_t index) override;
            ENGINE_INTERFACE_API void notify_control_list_cleared() override;
            ENGINE_INTERFACE_API virtual render_rectangle_t get_menu_rectangle() const;
            ENGINE_INTERFACE_API virtual void render_window_frame(render_context &context, bool spatial_handle) const;
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_control_rectangle(const control &item, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API double get_content_top() const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_menu_changed;
            event_container<event_args_t> on_title_changed;
            event_container<event_args_t> on_title_foreground_color_changed;
            event_container<event_args_t> on_title_background_color_changed;
            event_container<event_args_t> on_title_font_changed;
            event_container<event_args_t> on_icon_changed;
            event_container<event_args_t> on_rotation_changed;
            event_container<event_args_t> on_curvature_changed;
            event_container<event_args_t> on_startup_position_changed;
            event_container<event_args_t> on_curvature_adjustable_changed;
            event_container<event_args_t> on_reference_object_changed;
            event_container<event_args_t> on_show_title_bar_changed;
            event_container<event_args_t> on_show_border_changed;
            event_container<event_args_t> on_tracking_mode_set_changed;
            event_container<event_args_t> on_show_close_button_changed;
            event_container<event_args_t> on_movable_changed;
            event_container<event_args_t> on_rotatable_changed;
            event_container<event_args_t> on_resizable_changed;
            event_container<event_args_t> on_scalable_changed;
            event_container<event_args_t> on_load;
            event_container<event_args_t> on_shown;
            event_container<global_pointer_event_args_t> on_global_pointer_down;
            event_container<global_pointer_event_args_t> on_global_pointer_up;
            event_container<event_args_t> on_hidden;
            event_container<cancel_event_args_t> on_closing;
            event_container<event_args_t> on_closed;
            event_container<render_error_event_args_t> on_render_failed;
            event_container<event_args_t> on_tracking_lost;
            event_container<event_args_t> on_tracking_restored;
            event_container<event_args_t> on_activated;
            event_container<event_args_t> on_deactivated;
            event_container<event_args_t> on_move_start;
            event_container<interaction_end_event_args_t> on_move_end;
            event_container<event_args_t> on_resize_start;
            event_container<interaction_end_event_args_t> on_resize_end;
            event_container<event_args_t> on_scale_start;
            event_container<interaction_end_event_args_t> on_scale_end;
            event_container<event_args_t> on_curvature_adjust_start;
            event_container<interaction_end_event_args_t> on_curvature_adjust_end;

            ENGINE_INTERFACE_API explicit window(const u32string &name);
            ENGINE_INTERFACE_API virtual const std::shared_ptr<menubar> &get_menu() const;
            ENGINE_INTERFACE_API virtual void set_menu(std::shared_ptr<menubar> value);
            ENGINE_INTERFACE_API void set_visible(bool value) override;
            ENGINE_INTERFACE_API virtual const u32string &get_title() const;
            ENGINE_INTERFACE_API virtual void set_title(const u32string &value);
            ENGINE_INTERFACE_API virtual uint32_t get_title_foreground_color() const;
            ENGINE_INTERFACE_API virtual void set_title_foreground_color(uint32_t value);
            ENGINE_INTERFACE_API virtual uint32_t get_title_background_color() const;
            ENGINE_INTERFACE_API virtual void set_title_background_color(uint32_t value);
            ENGINE_INTERFACE_API virtual const font_t &get_title_font() const;
            ENGINE_INTERFACE_API virtual void set_title_font(const font_t &value);
            ENGINE_INTERFACE_API virtual const std::shared_ptr<const drawing_image> &get_icon() const;
            ENGINE_INTERFACE_API static std::shared_ptr<const drawing_image> get_default_icon();
            ENGINE_INTERFACE_API virtual void set_icon(std::shared_ptr<const drawing_image> value);
            ENGINE_INTERFACE_API virtual double get_physical_scale() const;
            ENGINE_INTERFACE_API virtual void set_physical_scale(double value);
            ENGINE_INTERFACE_API virtual double get_curvature() const;
            ENGINE_INTERFACE_API virtual void set_curvature(double value);
            ENGINE_INTERFACE_API virtual startup_position_t get_startup_position() const;
            ENGINE_INTERFACE_API virtual void set_startup_position(startup_position_t value);
            ENGINE_INTERFACE_API virtual const vec3_t &get_position() const;
            ENGINE_INTERFACE_API virtual void set_position(const vec3_t &value);
            ENGINE_INTERFACE_API virtual const vec3_t &get_rotation() const;
            ENGINE_INTERFACE_API virtual void set_rotation(const vec3_t &value);
            ENGINE_INTERFACE_API virtual reference_object_t get_reference_object() const;
            ENGINE_INTERFACE_API virtual void set_reference_object(reference_object_t value);
            ENGINE_INTERFACE_API virtual bool get_show_title_bar() const;
            ENGINE_INTERFACE_API virtual void set_show_title_bar(bool value);
            ENGINE_INTERFACE_API virtual bool get_show_border() const;
            ENGINE_INTERFACE_API virtual void set_show_border(bool value);
            ENGINE_INTERFACE_API virtual const std::set<reference_object_t> &get_tracking_mode_set() const;
            ENGINE_INTERFACE_API virtual void set_tracking_mode_set(const std::set<reference_object_t> &value);
            ENGINE_INTERFACE_API virtual bool get_show_close_button() const;
            ENGINE_INTERFACE_API virtual void set_show_close_button(bool value);
            ENGINE_INTERFACE_API virtual bool get_movable() const;
            ENGINE_INTERFACE_API virtual void set_movable(bool value);
            ENGINE_INTERFACE_API virtual bool get_rotatable() const;
            ENGINE_INTERFACE_API virtual void set_rotatable(bool value);
            ENGINE_INTERFACE_API virtual bool get_resizable() const;
            ENGINE_INTERFACE_API virtual void set_resizable(bool value);
            ENGINE_INTERFACE_API virtual bool get_scalable() const;
            ENGINE_INTERFACE_API virtual void set_scalable(bool value);
            ENGINE_INTERFACE_API virtual bool get_curvature_adjustable() const;
            ENGINE_INTERFACE_API virtual void set_curvature_adjustable(bool value);
            ENGINE_INTERFACE_API virtual double get_physical_width() const;
            ENGINE_INTERFACE_API virtual double get_physical_height() const;
            ENGINE_INTERFACE_API ~window() override;
            ENGINE_INTERFACE_API virtual void show();
            ENGINE_INTERFACE_API void show_hidden();
            ENGINE_INTERFACE_API virtual void hide();
            ENGINE_INTERFACE_API virtual bool close(bool force = false);
            ENGINE_INTERFACE_API virtual void activate();
            ENGINE_INTERFACE_API virtual dialog_result_t show_dialog(window &owner_window);
            ENGINE_INTERFACE_API virtual bool get_loaded() const;
            ENGINE_INTERFACE_API virtual bool get_closed() const;
            ENGINE_INTERFACE_API virtual dialog_result_t get_dialog_result() const;
            ENGINE_INTERFACE_API virtual void set_dialog_result(dialog_result_t value);
            ENGINE_INTERFACE_API void set_rect(const rectangle_t &value) override;
            ENGINE_INTERFACE_API virtual void set_size(uint64_t width, uint64_t height);
            ENGINE_INTERFACE_API bool get_is_tracking_available(reference_object_t mode) const;
            ENGINE_INTERFACE_API virtual void reparent(reference_object_t reference, bool keep_world = false);
            ENGINE_INTERFACE_API virtual std::optional<pose_t> get_world_transform() const;
            ENGINE_INTERFACE_API virtual bool get_auxiliary() const;
            ENGINE_INTERFACE_API virtual void set_auxiliary(bool value);
            ENGINE_INTERFACE_API virtual bool center_at_view(double distance);
    };
}