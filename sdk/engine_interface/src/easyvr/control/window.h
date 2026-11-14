#pragma once

#include "engine_interface_api.h"
#include "container_control.h"
#include "reference_object.h"
#include "common/value.h"
#include "geometry/vec3.h"
#include "geometry/quat.h"
#include "geometry/pose.h"
#include "client/dialog_future.h"
#include "render/render_style.h"
#include "event/event_container.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>

class drawing_image;

namespace easyvr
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
            friend class tooltip;
            friend class command_renderer;
            quat_t orientation;
            uint64_t owner = 0u;
            json dialog_result;
            std::shared_ptr<dialog_future> pending_dialog;
            bool closed = false;
            bool loaded = false;
            bool dialog = false;
            bool closing = false;
            bool internal = false;
            bool tracked = true;
            bool physical_scale_configured = false;
            bool startup_position_applied = false;
            bool tracking_popup_open = false;
            std::shared_ptr<menubar> menu;
            static constexpr std::array<reference_object_type_t, 5u> TRACKING_ORDER{reference_object_type_t::world, reference_object_type_t::body, reference_object_type_t::left, reference_object_type_t::right, reference_object_type_t::head};
            static constexpr std::size_t ROTATION_HANDLE_COUNT = 8u;
            static constexpr std::size_t ROTATION_HANDLE_OPPOSITE_OFFSET = ROTATION_HANDLE_COUNT / 2u;
            static constexpr double FRAME_THICKNESS = 20.0;
            static constexpr double HANDLE_LENGTH = 80.0;
            static constexpr double BAR_GAP = 8.0;
            static constexpr double ROTATION_HANDLE_MINIMUM_SIZE = 96.0;
            static constexpr double ROTATION_AXIS_LABEL_WIDTH = 52.0;
            static constexpr double ROTATION_AXIS_LABEL_HEIGHT = 24.0;
            static constexpr double ROTATION_AXIS_LABEL_INSET = 16.0;
            static constexpr uint64_t ROTATION_AXIS_LABEL_FONT_SIZE = 14u;
            static constexpr std::array<vec3_t, ROTATION_HANDLE_COUNT> ROTATION_HANDLE_DIRECTION_LIST{vec3_t{0.0, 1.0, 0.0}, vec3_t{1.0, 1.0, 0.0}, vec3_t{1.0, 0.0, 0.0}, vec3_t{1.0, -1.0, 0.0}, vec3_t{0.0, -1.0, 0.0}, vec3_t{-1.0, -1.0, 0.0}, vec3_t{-1.0, 0.0, 0.0}, vec3_t{-1.0, 1.0, 0.0}};
            friend class ui_runtime;
            friend class menubar;

            double get_title_bottom() const;
            void set_orientation(const quat_t &value);
            double get_rotation_frame_thickness() const;
            render_rectangle_t get_body_rectangle() const;
            render_rectangle_t get_close_button_rectangle() const;
            render_rectangle_t get_rotation_handle_rectangle(std::size_t index) const;
            std::optional<std::size_t> get_rotation_handle_at(double left, double top) const;
            vec3_t get_rotation_axis(std::size_t first, std::size_t second) const;
            void render_rotation_handle(render_context &context) const;
            render_rectangle_t get_tracking_button_rectangle() const;
            render_rectangle_t get_tracking_popup_rectangle() const;
            std::optional<reference_object_type_t> get_tracking_mode_at(double left, double top) const;
            std::set<reference_object_type_t> get_available_tracking_mode_set() const;
            bool get_is_tracking_available(reference_object_type_t mode) const;
            void close_tracking_popup();
            void render_tracking_popup(render_context &context) const;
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
            reference_object_t reference_object;
            bool show_title_bar = true;
            std::set<reference_object_type_t> tracking_mode_set{reference_object_type_t::world, reference_object_type_t::body, reference_object_type_t::left, reference_object_type_t::right, reference_object_type_t::head};
            bool show_close_button = true;
            bool movable = true;
            bool resizable = true;
            bool curvature_adjustable = true;

            ENGINE_INTERFACE_API virtual render_rectangle_t get_menu_rectangle() const;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API bool get_is_visual_property(const u32string &key) const override;
            ENGINE_INTERFACE_API virtual void render_window_frame(render_context &context, bool spatial_handle) const;
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API double get_content_top() const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_menu_changed;
            event_container<event_data_t &> on_title_changed;
            event_container<event_data_t &> on_title_foreground_color_changed;
            event_container<event_data_t &> on_title_background_color_changed;
            event_container<event_data_t &> on_title_font_changed;
            event_container<event_data_t &> on_icon_changed;
            event_container<event_data_t &> on_rotation_changed;
            event_container<event_data_t &> on_curvature_changed;
            event_container<event_data_t &> on_startup_position_changed;
            event_container<event_data_t &> on_curvature_adjustable_changed;
            event_container<event_data_t &> on_reference_object_changed;
            event_container<event_data_t &> on_show_title_bar_changed;
            event_container<event_data_t &> on_tracking_mode_set_changed;
            event_container<event_data_t &> on_show_close_button_changed;
            event_container<event_data_t &> on_movable_changed;
            event_container<event_data_t &> on_resizable_changed;
            event_container<event_data_t &> on_load;
            event_container<event_data_t &> on_shown;
            event_container<event_data_t &> on_hidden;
            event_container<event_data_t &> on_closing;
            event_container<event_data_t &> on_closed;
            event_container<event_data_t &> on_dialog_finished;
            event_container<event_data_t &> on_render_failed;
            event_container<event_data_t &> on_tracking_lost;
            event_container<event_data_t &> on_tracking_restored;
            event_container<event_data_t &> on_activated;
            event_container<event_data_t &> on_deactivated;
            event_container<event_data_t &> on_move_start;
            event_container<event_data_t &> on_move_end;
            event_container<event_data_t &> on_resize_start;
            event_container<event_data_t &> on_resize_end;
            event_container<event_data_t &> on_curvature_adjust_start;
            event_container<event_data_t &> on_curvature_adjust_end;

            ENGINE_INTERFACE_API explicit window(const u32string &name);
            ENGINE_INTERFACE_API virtual const std::shared_ptr<menubar> &get_menu() const;
            ENGINE_INTERFACE_API virtual void set_menu(std::shared_ptr<menubar> value);
            ENGINE_INTERFACE_API std::vector<control *> get_child_list() const override;
            ENGINE_INTERFACE_API std::vector<control *> get_active_child_list() const override;
            ENGINE_INTERFACE_API bool contains_child(const control &child) const override;
            ENGINE_INTERFACE_API bool contains_child(const u32string &child_name) const override;
            ENGINE_INTERFACE_API size_t get_child_count() const override;
            ENGINE_INTERFACE_API control &get_child(size_t index) const override;
            ENGINE_INTERFACE_API control &get_child(const u32string &child_name) const override;
            ENGINE_INTERFACE_API size_t get_child_index(const control &child) const override;
            ENGINE_INTERFACE_API void insert_child(size_t index, control &child, const u32string &text) override;
            ENGINE_INTERFACE_API void insert_child(size_t index, std::shared_ptr<control> child, const u32string &text) override;
            ENGINE_INTERFACE_API std::shared_ptr<control> remove_child(control &child) override;
            ENGINE_INTERFACE_API void clear_child_list() override;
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
            ENGINE_INTERFACE_API virtual const reference_object_t &get_reference_object() const;
            ENGINE_INTERFACE_API virtual void set_reference_object(const reference_object_t &value);
            ENGINE_INTERFACE_API virtual bool get_show_title_bar() const;
            ENGINE_INTERFACE_API virtual void set_show_title_bar(bool value);
            ENGINE_INTERFACE_API virtual const std::set<reference_object_type_t> &get_tracking_mode_set() const;
            ENGINE_INTERFACE_API virtual void set_tracking_mode_set(const std::set<reference_object_type_t> &value);
            ENGINE_INTERFACE_API virtual bool get_show_close_button() const;
            ENGINE_INTERFACE_API virtual void set_show_close_button(bool value);
            ENGINE_INTERFACE_API virtual bool get_movable() const;
            ENGINE_INTERFACE_API virtual void set_movable(bool value);
            ENGINE_INTERFACE_API virtual bool get_resizable() const;
            ENGINE_INTERFACE_API virtual void set_resizable(bool value);
            ENGINE_INTERFACE_API virtual bool get_curvature_adjustable() const;
            ENGINE_INTERFACE_API virtual void set_curvature_adjustable(bool value);
            ENGINE_INTERFACE_API virtual double get_physical_width() const;
            ENGINE_INTERFACE_API virtual double get_physical_height() const;
            ENGINE_INTERFACE_API ~window() override;
            ENGINE_INTERFACE_API virtual void show();
            ENGINE_INTERFACE_API virtual void hide();
            ENGINE_INTERFACE_API virtual bool close(const json &result = "cancel", bool force = false);
            ENGINE_INTERFACE_API virtual void activate();
            ENGINE_INTERFACE_API virtual std::shared_ptr<dialog_future> show_dialog(window &owner_window);
            ENGINE_INTERFACE_API virtual bool get_loaded() const;
            ENGINE_INTERFACE_API virtual bool get_closed() const;
            ENGINE_INTERFACE_API virtual bool get_dialog_active() const;
            ENGINE_INTERFACE_API virtual const json &get_dialog_result() const;
            ENGINE_INTERFACE_API void set_rect(const rectangle_t &value) override;
            ENGINE_INTERFACE_API virtual void set_size(uint64_t width, uint64_t height);
            ENGINE_INTERFACE_API virtual void reparent(const reference_object_t &reference, bool keep_world = true);
            ENGINE_INTERFACE_API virtual std::optional<pose_t> get_world_transform() const;
            ENGINE_INTERFACE_API virtual bool get_auxiliary() const;
            ENGINE_INTERFACE_API virtual void set_auxiliary(bool value);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"title", &window::get_title, &window::set_title);
                callback(U"title_foreground_color", &window::get_title_foreground_color, &window::set_title_foreground_color);
                callback(U"title_background_color", &window::get_title_background_color, &window::set_title_background_color);
                callback(U"title_font", &window::get_title_font, &window::set_title_font);
                callback(U"physical_scale", &window::get_physical_scale, &window::set_physical_scale);
                callback(U"curvature", &window::get_curvature, &window::set_curvature);
                callback(U"startup_position", &window::get_startup_position, &window::set_startup_position);
                callback(U"curvature_adjustable", &window::get_curvature_adjustable, &window::set_curvature_adjustable);
                callback(U"position", &window::get_position, &window::set_position);
                callback(U"rotation", &window::get_rotation, &window::set_rotation);
                callback(U"reference_object", &window::get_reference_object, &window::set_reference_object);
                callback(U"show_title_bar", &window::get_show_title_bar, &window::set_show_title_bar);
                callback(U"tracking_mode_set", &window::get_tracking_mode_set, &window::set_tracking_mode_set);
                callback(U"show_close_button", &window::get_show_close_button, &window::set_show_close_button);
                callback(U"movable", &window::get_movable, &window::set_movable);
                callback(U"resizable", &window::get_resizable, &window::set_resizable);
            }
    };
}