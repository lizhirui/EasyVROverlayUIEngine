#pragma once

#include "designer_control_registry.h"
#include "designer_language.h"
#include "document/design_document.h"
#include <easyvrui.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <exception>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class design_surface : public easyvrui::control
{
    private:
        enum class drag_mode_t
        {
            none,
            create,
            move,
            resize,
            marquee
        };

        static constexpr double MINIMUM_ZOOM = 0.1;
        static constexpr double MAXIMUM_ZOOM = 4.0;
        static constexpr double MARGIN = 16.0;
        static constexpr double GRID_STEP = 8.0;
        static constexpr double DRAG_START_DISTANCE = 8.0;
        static constexpr double SNAP_HYSTERESIS = GRID_STEP * 0.125;
        static constexpr double HANDLE_SIZE = 16.0;
        static constexpr double HANDLE_HIT_PADDING = 4.0;
        static constexpr std::array<easyvrui::vec3_t, 8u> HANDLE_DIRECTION_LIST{easyvrui::vec3_t{0.0, 0.0, 0.0}, easyvrui::vec3_t{0.5, 0.0, 0.0}, easyvrui::vec3_t{1.0, 0.0, 0.0}, easyvrui::vec3_t{1.0, 0.5, 0.0}, easyvrui::vec3_t{1.0, 1.0, 0.0}, easyvrui::vec3_t{0.5, 1.0, 0.0}, easyvrui::vec3_t{0.0, 1.0, 0.0}, easyvrui::vec3_t{0.0, 0.5, 0.0}};
        static constexpr uint64_t MINIMUM_DIMENSION = 8u;
        static constexpr uint32_t CANVAS_COLOR = 0x101b2affu;
        static constexpr uint32_t SELECTION_COLOR = 0x6eb9ffffu;
        static constexpr uint64_t DEFAULT_CONTROL_WIDTH = 140u;
        static constexpr uint64_t DEFAULT_CONTROL_HEIGHT = 44u;
        designer_language language;
        std::shared_ptr<designer_control_registry> registry;
        std::shared_ptr<design_document> document;
        std::shared_ptr<easyvrui::window> preview;
        std::unordered_map<uint64_t, std::shared_ptr<easyvrui::control>> instance_map;
        std::unordered_map<uint64_t, int64_t> tab_view_map;
        std::vector<uint64_t> selection_list;
        std::unordered_map<uint64_t, easyvrui::rectangle_t> drag_rectangle_map;
        std::u32string tool_type;
        std::u32string active_hand;
        double zoom = 1.0;
        drag_mode_t drag_mode = drag_mode_t::none;
        easyvrui::vec3_t drag_start;
        easyvrui::vec3_t drag_current;
        int64_t resize_handle = -1;
        bool owns_transaction = false;
        bool drag_threshold_crossed = false;
        double snapped_drag_x = 0.0;
        double snapped_drag_y = 0.0;
        uint64_t marquee_parent_key = 0u;
        uint64_t pending_click_key = 0u;
        bool extend_selection = false;
        std::vector<uint64_t> drag_selection_list;

        struct menu_row_t
        {
            uint64_t key = 0u;
            size_t depth = 0u;
            easyvrui::render_rectangle_t rectangle;
            bool header = false;
        };

        struct menu_layout_t
        {
            std::vector<menu_row_t> row_list;
            std::vector<easyvrui::render_rectangle_t> popup_list;
        };

        static constexpr double MENU_TEXT_PADDING = 8.0;
        static constexpr double MENU_ICON_EXTENT = 24.0;
        static constexpr double MENU_MINIMUM_WIDTH = 160.0;
        static constexpr double MENU_SEPARATOR_HEIGHT = 8.0;
        std::vector<uint64_t> menu_path;
        uint64_t menu_hover_key = 0u;
        uint64_t menu_switched_key = 0u;
        bool menu_pressed = false;
        std::u32string menu_hand;
        std::u32string menu_hover_hand;

        uint64_t get_menu_key() const;
        std::u32string get_menu_label(const std::u32string &text) const;
        double measure_menu_text(const std::u32string &text, const easyvrui::font_t &font) const;
        menu_layout_t get_menu_layout() const;
        bool process_menu_input(easyvrui::control_input_event_args_t &event);
        void render_menu(easyvrui::render_context &context) const;
        void close_menu();
        double snap_coordinate(double value) const;
        double snap_drag_coordinate(double value, double previous) const;
        void nudge_selection(double dx, double dy);
        easyvrui::vec3_t get_pointer_point(const easyvrui::control_input_event_args_t &event) const;
        easyvrui::render_rectangle_t get_node_rectangle(uint64_t key) const;
        easyvrui::render_rectangle_t get_node_content_rectangle(uint64_t key) const;
        easyvrui::render_rectangle_t get_resize_handle_rectangle(uint64_t key, size_t index) const;
        easyvrui::render_rectangle_t get_selection_clip_rectangle(uint64_t key) const;
        bool get_is_node_visible(uint64_t key) const;
        uint64_t get_marquee_parent(const design_node_t &node, const easyvrui::render_rectangle_t &rectangle) const;
        void render_selection(easyvrui::render_context &context, uint64_t key, const easyvrui::render_rectangle_t &full) const;
        uint64_t get_hit_node(const design_node_t &node, double left, double top, bool container_only) const;
        void apply_node(const design_node_t &node, easyvrui::control &item) const;
        std::shared_ptr<easyvrui::control> build_node(const design_node_t &node, bool design_mode = true);
        void apply_node_after_layout(const design_node_t &node, easyvrui::control &item, bool design_mode);
        void set_tab_view(uint64_t key, easyvrui::tabcontrol &tab, int64_t index);
        void emit_selection();
        void reset_drag_state();
        void report_error(const std::exception &error);
        void refresh_extent();
        void update_rectangle(uint64_t key, const easyvrui::rectangle_t &rectangle);
        std::u32string get_unique_name(uint64_t parent_key, const std::u32string &type) const;
        void begin_drag(easyvrui::control_input_event_args_t &event);
        void update_drag(const easyvrui::control_input_event_args_t &event);
        void finish_drag();

    protected:
        void process_input(easyvrui::control_input_event_args_t &event) override;
        void render(easyvrui::render_context &context) const override;

    public:
        easyvrui::event_container<easyvrui::render_error_event_args_t> on_error;
        easyvrui::event_container<easyvrui::event_args_t> on_selection_changed;
        easyvrui::event_container<easyvrui::event_args_t> on_design_changed;
        std::function<void(const std::u32string &)> command_handler;

        explicit design_surface(const std::u32string &name);
        ~design_surface() override;
        bool is_focusable() const override;
        virtual void set_document(std::shared_ptr<design_document> value, std::shared_ptr<designer_control_registry> factory);
        virtual const std::shared_ptr<design_document> &get_document() const;
        virtual const std::vector<uint64_t> &get_selection_list() const;
        virtual easyvrui::render_rectangle_t get_design_rectangle() const;
        virtual void set_selection_list(std::vector<uint64_t> value);
        void reveal_node(uint64_t key);
        virtual void set_tool_type(const std::u32string &value);
        virtual std::shared_ptr<easyvrui::control> create_control_preview(const std::u32string &type) const;
        virtual bool get_control_placement(const std::u32string &type, double local_left, double local_top, uint64_t &parent_key, easyvrui::rectangle_t &rectangle) const;
        virtual bool create_control_at(const std::u32string &type, double local_left, double local_top);
        virtual void set_zoom(double value);
        virtual double get_zoom() const;
        virtual void cancel_interaction();
        virtual void rebuild_preview();
        virtual void refresh_node(uint64_t key);
        virtual std::shared_ptr<easyvrui::control> get_preview_control(uint64_t key) const;
        virtual std::shared_ptr<easyvrui::window> create_preview_window(std::unordered_map<uint64_t, std::weak_ptr<easyvrui::control>> *runtime_control_map = nullptr) const;
};