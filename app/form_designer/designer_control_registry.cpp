#include "designer_control_registry.h"
#include "designer_preview_window.h"
#include "designer_error.h"
#include "drawing_image.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/internal/control_access.h"
#include "easyvr/control/button.h"
#include "easyvr/control/checkbox.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/grid.h"
#include "easyvr/control/image.h"
#include "easyvr/control/item_control.h"
#include "easyvr/control/label.h"
#include "easyvr/control/listbox.h"
#include "easyvr/control/listview.h"
#include "easyvr/control/menubar.h"
#include "easyvr/control/menuitem.h"
#include "easyvr/control/numericupdown.h"
#include "easyvr/control/panel.h"
#include "easyvr/control/progressbar.h"
#include "easyvr/control/radiobutton.h"
#include "easyvr/control/screen.h"
#include "easyvr/control/scrollpanel.h"
#include "easyvr/control/selection_control.h"
#include "easyvr/control/slider.h"
#include "easyvr/control/splitter.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/control/textbox.h"
#include "easyvr/control/toolbar.h"
#include "easyvr/control/treeview.h"
#include "easyvr/control/window.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <type_traits>
#include <vector>
#include <variant>
#include <unordered_map>

using namespace std;
using namespace easyvr;

designer_control_registry::designer_control_registry()
{
    register_control(U"window", [](const u32string &name)
    {
        return make_shared<window>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed", U"on_menu_changed", U"on_title_changed", U"on_title_foreground_color_changed", U"on_title_background_color_changed", U"on_title_font_changed", U"on_rotation_changed", U"on_curvature_changed", U"on_reference_object_changed", U"on_show_title_bar_changed", U"on_tracking_mode_set_changed", U"on_show_close_button_changed", U"on_movable_changed", U"on_resizable_changed", U"on_load", U"on_shown", U"on_hidden", U"on_closing", U"on_closed", U"on_dialog_finished", U"on_render_failed", U"on_tracking_lost", U"on_tracking_restored", U"on_activated", U"on_deactivated", U"on_move_start", U"on_move_end", U"on_resize_start", U"on_resize_end", U"on_curvature_adjust_start", U"on_curvature_adjust_end"});

    register_control(U"label", [](const u32string &name)
    {
        return make_shared<label>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_text_changed"});

    register_control(U"button", [](const u32string &name)
    {
        return make_shared<button>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_text_changed"});

    register_control(U"textbox", [](const u32string &name)
    {
        return make_shared<textbox>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_text_changed", U"on_read_only_changed", U"on_selectable_changed", U"on_selection_changed", U"on_max_length_changed", U"on_multiline_changed", U"on_horizontal_scrollbar_visible_changed", U"on_vertical_scrollbar_visible_changed", U"on_text_input", U"on_composition_changed"});

    register_control(U"combobox", [](const u32string &name)
    {
        return make_shared<combobox>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_item_list_changed", U"on_selection_changed", U"on_selected_index_changed", U"on_scroll_offset_changed", U"on_row_height_changed", U"on_editable_changed", U"on_text_changed", U"on_text_input", U"on_composition_changed"});

    register_control(U"listbox", [](const u32string &name)
    {
        return make_shared<listbox>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_item_list_changed", U"on_selection_changed", U"on_selected_index_changed", U"on_scroll_offset_changed", U"on_row_height_changed"});

    register_control(U"listview", [](const u32string &name)
    {
        return make_shared<listview>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_column_list_changed", U"on_column_width_changed", U"on_column_click", U"on_selection_changed", U"on_cell_double_click", U"on_cell_value_changed", U"on_scroll_offset_changed", U"on_horizontal_scroll_offset_changed", U"on_row_height_changed", U"on_header_height_changed", U"on_edit_started", U"on_edit_committed", U"on_edit_cancelled", U"on_edit_failed", U"on_row_list_changed", U"on_row_double_click"});

    register_control(U"grid", [](const u32string &name)
    {
        return make_shared<grid>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_column_list_changed", U"on_column_width_changed", U"on_column_click", U"on_selection_changed", U"on_cell_double_click", U"on_cell_value_changed", U"on_scroll_offset_changed", U"on_horizontal_scroll_offset_changed", U"on_row_height_changed", U"on_header_height_changed", U"on_edit_started", U"on_edit_committed", U"on_edit_cancelled", U"on_edit_failed"});

    register_control(U"checkbox", [](const u32string &name)
    {
        return make_shared<checkbox>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_text_changed", U"on_checked_changed"});

    register_control(U"radiobutton", [](const u32string &name)
    {
        return make_shared<radiobutton>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_text_changed", U"on_checked_changed"});

    register_control(U"numericupdown", [](const u32string &name)
    {
        return make_shared<numericupdown>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_value_changed", U"on_minimum_changed", U"on_maximum_changed", U"on_step_changed", U"on_decimal_places_changed"});

    register_control(U"slider", [](const u32string &name)
    {
        return make_shared<slider>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_minimum_changed", U"on_maximum_changed", U"on_value_changed", U"on_orientation_changed", U"on_drag_start", U"on_drag_end"});

    register_control(U"progressbar", [](const u32string &name)
    {
        return make_shared<progressbar>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_minimum_changed", U"on_maximum_changed", U"on_value_changed"});

    register_control(U"panel", [](const u32string &name)
    {
        return make_shared<panel>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed"});

    register_control(U"scrollpanel", [](const u32string &name)
    {
        return make_shared<scrollpanel>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed", U"on_horizontal_scrollbar_visible_changed", U"on_vertical_scrollbar_visible_changed", U"on_horizontal_scroll_offset_changed", U"on_vertical_scroll_offset_changed"});

    register_control(U"tabcontrol", [](const u32string &name)
    {
        return make_shared<tabcontrol>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed", U"on_selected_index_changed", U"on_tab_position_changed", U"on_tab_size_changed", U"on_tab_font_changed", U"on_tab_foreground_color_changed", U"on_tab_background_color_changed", U"on_selected_tab_foreground_color_changed", U"on_selected_tab_background_color_changed", U"on_page_added", U"on_page_removed", U"on_page_text_changed", U"on_selection_changed"});

    register_control(U"tabpage", [](const u32string &name)
    {
        return make_shared<tabpage>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed"});

    register_control(U"treeview", [](const u32string &name)
    {
        return make_shared<treeview>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_foreground_color_changed", U"on_font_changed", U"on_node_list_changed", U"on_selection_changed", U"on_node_expanded", U"on_node_collapsed", U"on_node_activated", U"on_scroll_offset_changed"});

    register_control(U"image", [](const u32string &name)
    {
        return make_shared<image>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_source_changed", U"on_stretch_mode_changed", U"on_source_unavailable"});

    register_control(U"screen", [](const u32string &name)
    {
        return make_shared<screen>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_screen_id_changed", U"on_screen_unavailable", U"on_screen_restored"});

    register_control(U"splitter", [](const u32string &name)
    {
        return make_shared<splitter>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed", U"on_orientation_changed", U"on_split_position_changed", U"on_split_start", U"on_split_end"});

    register_control(U"toolbar", [](const u32string &name)
    {
        return make_shared<toolbar>(name);
    }, {U"on_control_added", U"on_control_removed", U"on_tool_size_changed", U"on_spacing_changed"});

    register_control(U"menubar", [](const u32string &name)
    {
        return make_shared<menubar>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed", U"on_item_added", U"on_item_removed", U"on_font_changed", U"on_row_height_changed", U"on_opening", U"on_closed"});

    register_control(U"menuitem", [](const u32string &name)
    {
        return make_shared<menuitem>(name);
    }, {U"on_disposed", U"on_property_changed", U"on_controller_input", U"on_background_color_changed", U"on_visible_changed", U"on_enabled_changed", U"on_tab_index_changed", U"on_moved", U"on_size_changed", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_move", U"on_pointer_down", U"on_pointer_up", U"on_click", U"on_scroll", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_control_added", U"on_control_removed", U"on_item_added", U"on_item_removed", U"on_text_changed", U"on_icon_changed", U"on_shortcut_changed", U"on_checkable_changed", U"on_checked_changed", U"on_separator_changed", U"on_opening", U"on_closed"});
}

void designer_control_registry::register_control(const u32string &type, function<shared_ptr<control>(const u32string &)> factory, vector<u32string> event_list)
{
    if((type.empty() || !factory) || entry_map.contains(type))
    {
        throw designer_error(U"designer_type", "control type is unique and factory is callable");
    }

    type_list.push_back(type);
    entry_map.emplace(type, entry_t{move(factory), move(event_list)});
}

bool designer_control_registry::contains(const u32string &type) const
{
    return entry_map.contains(type);
}

const vector<u32string> &designer_control_registry::get_type_list() const
{
    return type_list;
}

shared_ptr<control> designer_control_registry::create_control(const u32string &type, const u32string &name, bool design_mode) const
{
    auto found = entry_map.find(type);

    if(found == entry_map.end())
    {
        throw designer_error(U"designer_type", "entry_map.contains(type)");
    }

    auto item = (design_mode && (type == U"window")) ? static_pointer_cast<control>(make_shared<designer_preview_window>(name)) : found->second.factory(name);

    if(!item || (item->get_name() != name))
    {
        throw designer_error(U"designer_type", "factory returns the requested control type and name");
    }

    return item;
}

void designer_control_registry::apply_property_map(control &item, const property_container &value, const filesystem::path &) const
{
    property_container supported;
    control_access::get_property_container(item, supported);
    auto surface = dynamic_cast<window *>(&item);
    auto menu_item = dynamic_cast<menuitem *>(&item);
    auto image_control = dynamic_cast<image *>(&item);

    for(const auto &[name, property] : value.get_item_list())
    {
        bool asset = ((name == U"icon") && ((surface != nullptr) || (menu_item != nullptr))) || ((name == U"image") && (image_control != nullptr));

        if(!supported.contains(name) && !asset)
        {
            throw designer_error(U"designer_property", "supported.contains(name) || asset");
        }
    }

    property_container native = value;

    for(const u32string &name : {U"image", U"icon"})
    {
        native.remove(name);
    }

    native.remove(U"selected_index");

    if(surface)
    {
        native.remove(U"visible");
    }

    control_access::set_property_container(item, native);

    if(surface && value.contains(U"visible"))
    {
        surface->control::set_visible(value.get_property<bool>(U"visible"));
    }

    if((surface || menu_item) && value.contains(U"icon"))
    {
        const auto &text = value.get_property<u32string>(U"icon");
        shared_ptr<const drawing_image> icon;

        if(!text.empty())
        {
            icon = drawing_image::load_ico(decode_base64(convert_u32str_to_str(text)));
        }

        if(surface)
        {
            surface->set_icon(icon);
        }
        else
        {
            menu_item->set_icon(icon);
        }
    }

    if(image_control && value.contains(U"image"))
    {
        auto text = value.get_property<u32string>(U"image");

        if(text.empty())
        {
            image_control->set_source({});
        }
        else
        {
            image_control->set_source(drawing_image::load_memory(decode_base64(convert_u32str_to_str(text))));
        }
    }
}

const property_container &designer_control_registry::get_default_property_container(const control &item) const
{
    auto found = default_property_cache.find(item.get_type());

    if(found != default_property_cache.end())
    {
        return found->second;
    }

    auto prototype = create_control(item.get_type(), item.get_name(), true);
    property_container value;
    control_access::get_property_container(*prototype, value);
    return default_property_cache.emplace(item.get_type(), move(value)).first->second;
}

vector<designer_property_t> designer_control_registry::get_property_list(const control &item) const
{
    property_container property_map;
    control_access::get_property_container(item, property_map);
    vector<designer_property_t> result;
    result.push_back(designer_property_t{U"name", item.get_name(), dynamic_cast<const window *>(&item) != nullptr});
    unordered_map<u32string, bool> writable_map;

    auto inspect_property = [&](u32string_view name, auto, auto setter)
    {
        writable_map.insert_or_assign(u32string(name), !is_same_v<decay_t<decltype(setter)>, nullptr_t>);
    };

    auto inspect_type = [&](auto *type)
    {
        using control_type = remove_pointer_t<decltype(type)>;

        if(dynamic_cast<const control_type *>(&item))
        {
            control_type::visit_property_table(inspect_property);
        }
    };

    control::visit_property_table(inspect_property);
    inspect_type(static_cast<text_control *>(nullptr));
    inspect_type(static_cast<selection_control *>(nullptr));
    inspect_type(static_cast<item_control *>(nullptr));
    inspect_type(static_cast<window *>(nullptr));
    inspect_type(static_cast<label *>(nullptr));
    inspect_type(static_cast<button *>(nullptr));
    inspect_type(static_cast<textbox *>(nullptr));
    inspect_type(static_cast<combobox *>(nullptr));
    inspect_type(static_cast<listbox *>(nullptr));
    inspect_type(static_cast<grid *>(nullptr));
    inspect_type(static_cast<listview *>(nullptr));
    inspect_type(static_cast<checkbox *>(nullptr));
    inspect_type(static_cast<radiobutton *>(nullptr));
    inspect_type(static_cast<numericupdown *>(nullptr));
    inspect_type(static_cast<slider *>(nullptr));
    inspect_type(static_cast<progressbar *>(nullptr));
    inspect_type(static_cast<panel *>(nullptr));
    inspect_type(static_cast<scrollpanel *>(nullptr));
    inspect_type(static_cast<tabcontrol *>(nullptr));
    inspect_type(static_cast<tabpage *>(nullptr));
    inspect_type(static_cast<treeview *>(nullptr));
    inspect_type(static_cast<image *>(nullptr));
    inspect_type(static_cast<screen *>(nullptr));
    inspect_type(static_cast<splitter *>(nullptr));
    inspect_type(static_cast<toolbar *>(nullptr));
    inspect_type(static_cast<menubar *>(nullptr));
    inspect_type(static_cast<menuitem *>(nullptr));
    static constexpr array RUNTIME_PROPERTY_LIST{u32string_view{U"type"}, u32string_view{U"parent"}, u32string_view{U"scroll_offset"}, u32string_view{U"horizontal_scroll_offset"}, u32string_view{U"vertical_scroll_offset"}, u32string_view{U"scroll_left"}, u32string_view{U"scroll_top"}, u32string_view{U"selection_list"}, u32string_view{U"selection_anchor"}, u32string_view{U"selection_active"}, u32string_view{U"selection_start"}, u32string_view{U"selection_length"}, u32string_view{U"selected_node"}};
    const bool IS_COMBOBOX = dynamic_cast<const combobox *>(&item) != nullptr;

    for(const auto &[name, value] : property_map.get_item_list())
    {
        if(ranges::find(RUNTIME_PROPERTY_LIST, u32string_view{name}) != RUNTIME_PROPERTY_LIST.end())
        {
            continue;
        }

        if(IS_COMBOBOX && (name == U"clear_selection_on_blank_click"))
        {
            continue;
        }

        auto found = writable_map.find(name);
        result.push_back(designer_property_t{name, value, ((found == writable_map.end()) || !found->second) || (name == U"selected_item")});
    }

    auto surface = dynamic_cast<const window *>(&item);
    auto menu_item = dynamic_cast<const menuitem *>(&item);

    if(surface || menu_item)
    {
        const auto &icon = surface ? surface->get_icon() : menu_item->get_icon();
        static const auto DEFAULT_ICON_DATA = convert_str_to_u32str(encode_base64(window::get_default_icon()->encode_ico()));
        auto encoded_icon = !icon ? u32string{} : ((icon == window::get_default_icon()) ? DEFAULT_ICON_DATA : convert_str_to_u32str(encode_base64(icon->encode_ico())));
        designer_property_t descriptor{U"icon", move(encoded_icon), false, false, {}, U"choose_icon"};
        descriptor.default_value = surface ? DEFAULT_ICON_DATA : u32string{};
        result.push_back(move(descriptor));
    }

    if(dynamic_cast<const image *>(&item))
    {
        result.push_back(designer_property_t{U"image", u32string{}, false, false, {}, U"choose_image"});
    }

    if(dynamic_cast<const grid *>(&item))
    {
        result.push_back(designer_property_t{U"column_list", u32string{U"..."}, false, false, {}, U"edit_collection"});
        result.push_back(designer_property_t{U"row_list", u32string{U"..."}, false, false, {}, U"edit_row_list"});
    }

    if(dynamic_cast<const treeview *>(&item))
    {
        result.push_back(designer_property_t{U"node_list", u32string(U"..."), false, false, {}, U"edit_collection"});
    }

    if(dynamic_cast<const tabcontrol *>(&item))
    {
        result.push_back(designer_property_t{U"tabpage_list", u32string(U"..."), false, false, {}, U"edit_tabpage_list"});
    }

    if(dynamic_cast<const menubar *>(&item))
    {
        result.push_back(designer_property_t{U"menuitem_list", u32string(U"..."), false, false, {}, U"edit_menu"});
    }

    if(dynamic_cast<const toolbar *>(&item))
    {
        result.push_back(designer_property_t{U"button_list", u32string(U"..."), false, false, {}, U"edit_toolbar"});
    }

    if(dynamic_cast<const item_control *>(&item) || dynamic_cast<const treeview *>(&item))
    {
        auto found = ranges::find(result, dynamic_cast<const treeview *>(&item) ? u32string(U"node_list") : u32string(U"item_list"), &designer_property_t::name);

        if(found != result.end())
        {
            found->action = U"edit_collection";
        }
    }

    for(auto &property : result)
    {
        if((property.name == U"orientation") && (dynamic_cast<const splitter *>(&item) || dynamic_cast<const slider *>(&item)))
        {
            property.choice_list[""] = {u32string(U"horizontal"), u32string(U"vertical")};
        }
        else if((property.name == U"stretch_mode") && dynamic_cast<const image *>(&item))
        {
            property.choice_list[""] = {u32string(U"fill"), u32string(U"contain"), u32string(U"cover"), u32string(U"none")};
        }
        else if(property.name == U"startup_position")
        {
            property.choice_list[""] = {u32string(U"none"), u32string(U"center")};
        }
        else if(holds_alternative<bool>(property.value))
        {
            property.choice_list[""] = {true, false};
        }
        else if(holds_alternative<font_t>(property.value))
        {
            property.action = U"choose_font";
        }
        else if(holds_alternative<reference_object_t>(property.value))
        {
            property.choice_list["type"] = {u32string(U"world"), u32string(U"body"), u32string(U"head"), u32string(U"left"), u32string(U"right"), u32string(U"window"), u32string(U"input_ui")};
        }
        else if(holds_alternative<tab_position_t>(property.value))
        {
            property.choice_list[""] = {u32string(U"top"), u32string(U"bottom"), u32string(U"left"), u32string(U"right")};
        }
        else if(holds_alternative<set<reference_object_type_t>>(property.value))
        {
            property.multi_choice = true;
            property.choice_list[""] = {u32string(U"world"), u32string(U"body"), u32string(U"head"), u32string(U"left"), u32string(U"right")};
        }
        else if(holds_alternative<grid_selection_mode_t>(property.value))
        {
            property.choice_list[""] = {u32string(U"cell"), u32string(U"row")};
        }
    }

    const auto &default_value = get_default_property_container(item);

    for(auto &property : result)
    {
        if(default_value.contains(property.name))
        {
            property.default_value = default_value.get_value(property.name);
        }
    }

    ranges::sort(result.begin() + static_cast<ptrdiff_t>(1u), result.end(), {}, &designer_property_t::name);
    return result;
}

vector<u32string> designer_control_registry::get_event_list(const u32string &type) const
{
    vector<u32string> result{U"on_click", U"on_pointer_enter", U"on_pointer_leave", U"on_pointer_down", U"on_pointer_up", U"on_focus_in", U"on_focus_out", U"on_key_down", U"on_key_up", U"on_property_changed", U"on_controller_input"};
    auto found = entry_map.find(type);

    if(found != entry_map.end())
    {
        for(const auto &name : found->second.event_list)
        {
            if(ranges::find(result, name) == result.end())
            {
                result.push_back(name);
            }
        }
    }

    return result;
}