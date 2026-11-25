#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace easyvrui
{
    class control;
    class menuitem;
    class tabpage;
    class listview_column;
    class listview_item;
    class tree_node;

    struct event_args_t
    {
    };

    struct cancel_event_args_t : event_args_t
    {
        bool cancel = false;
    };

    struct key_event_args_t : event_args_t
    {
        std::u32string key;
        bool shift = false;
        bool ctrl = false;
        bool alt = false;
        bool meta = false;
        bool handled = false;
    };

    struct text_input_event_args_t : event_args_t
    {
        std::u32string text;
        bool handled = false;
    };

    struct pointer_event_args_t : event_args_t
    {
        std::u32string hand;
        double left = 0.0;
        double top = 0.0;
        double x = 0.0;
        double y = 0.0;
        bool captured = false;
        bool cancelled = false;
        bool handled = false;
        bool has_position = false;
        bool has_local_position = false;
        bool shift = false;
        bool ctrl = false;
        bool alt = false;
        bool meta = false;
    };

    struct scroll_event_args_t : event_args_t
    {
        std::u32string hand;
        double delta_x = 0.0;
        double delta_y = 0.0;
        bool handled = false;
    };

    struct interaction_end_event_args_t : event_args_t
    {
        bool cancelled = false;
    };

    struct property_changed_event_args_t : event_args_t
    {
        std::u32string property_name;
    };

    struct control_collection_event_args_t : event_args_t
    {
        control *item = nullptr;
        size_t index = 0u;
    };

    struct menu_item_event_args_t : event_args_t
    {
        menuitem *item = nullptr;
        size_t index = 0u;
    };

    struct tabpage_event_args_t : event_args_t
    {
        tabpage *page = nullptr;
        size_t index = 0u;
    };

    struct listview_column_event_args_t : event_args_t
    {
        std::shared_ptr<listview_column> column;
        size_t index = 0u;
    };

    struct listview_item_event_args_t : event_args_t
    {
        std::shared_ptr<listview_item> item;
        size_t index = 0u;
    };

    struct grid_column_event_args_t : event_args_t
    {
        size_t index = 0u;
        uint64_t width = 0u;
    };

    struct grid_cell_event_args_t : event_args_t
    {
        uint64_t row = 0u;
        uint64_t column = 0u;
        std::u32string error;
    };

    struct tree_node_event_args_t : event_args_t
    {
        tree_node *node = nullptr;
    };

    struct render_error_event_args_t : event_args_t
    {
        std::string message;
    };

    struct controller_event_args_t : event_args_t
    {
        std::u32string hand;
        bool trigger = false;
        bool grip = false;
        uint8_t joystick_x = 128u;
        uint8_t joystick_y = 128u;
        bool joystick_pressed = false;
        bool primary = false;
        bool secondary = false;
    };

    struct global_pointer_event_args_t : event_args_t
    {
        std::u32string hand;
        std::u32string button;
        uint64_t timestamp_ms = 0u;
    };

    enum class control_input_type_t
    {
        none,
        click,
        focus_in,
        focus_out,
        pointer_enter,
        pointer_leave,
        pointer_move,
        pointer_down,
        pointer_up,
        scroll,
        key_down,
        key_up,
        text_input,
        controller_input
    };

    struct control_input_event_args_t : event_args_t
    {
        control_input_type_t type = control_input_type_t::none;
        std::u32string hand;
        std::u32string key;
        std::u32string text;
        double left = 0.0;
        double top = 0.0;
        double x = 0.0;
        double y = 0.0;
        int64_t steps = 0;
        bool horizontal = false;
        bool shift = false;
        bool ctrl = false;
        bool alt = false;
        bool meta = false;
        bool captured = false;
        bool cancelled = false;
        bool handled = false;
        bool has_position = false;
        bool has_local_position = false;
    };
}