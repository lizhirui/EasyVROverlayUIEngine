#include "python_control_registration.h"
#include "python_container_trampoline.h"
#include "python_control_binding.h"
#include "python_control_trampoline.h"
#include "python_event_binding.h"
#include "python_property_binding.h"
#include "easyvr/client/dialog_future.h"
#include "easyvr/common/error.h"
#include "easyvr/control/button.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/container_control.h"
#include "easyvr/control/control.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/item_collection.h"
#include "easyvr/control/item_control.h"
#include "easyvr/control/label.h"
#include "easyvr/control/listbox.h"
#include "easyvr/control/panel.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/control/tabpage_collection.h"
#include "easyvr/control/text_control.h"
#include "easyvr/control/textbox.h"
#include "easyvr/control/window.h"
#include "easyvr/event/event_container.h"
#include <pybind11/functional.h>
#include <pybind11/stl.h>
#include <memory>
#include <string>
#include <vector>

using namespace std;

void python_control_registration::bind_control_base(pybind11::module_ &module)
{
    using native_type = easyvr::control_base;
    pybind11::class_<native_type, pybind11::smart_holder> type(module, "control_base", pybind11::dynamic_attr());
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_disposed", &native_type::on_disposed);
    python_control_binding::bind_event<native_type>(type, "on_property_changed", &native_type::on_property_changed);
    python_control_binding::bind_event<native_type>(type, "on_controller_input", &native_type::on_controller_input);
    type.def_property_readonly("name", &native_type::get_name);
    type.def_property_readonly("type", &native_type::get_type);
    type.def_property_readonly("parent", &native_type::get_parent, pybind11::return_value_policy::reference_internal);
    type.def_property_readonly("disposed", &native_type::get_disposed);
    type.def("get_name", &native_type::get_name);
    type.def("get_type", &native_type::get_type);
    type.def("get_parent", &native_type::get_parent, pybind11::return_value_policy::reference_internal);
    type.def("get_disposed", &native_type::get_disposed);
    type.def("invalidate", &native_type::invalidate);
    type.def("dispose", &native_type::dispose);
    type.def("begin_invoke", &native_type::begin_invoke);

    type.def("process_input", [](native_type &self, easyvr::event_data_t &event)
    {
        self.process_input(event);
    });
}

void python_control_registration::bind_control(pybind11::module_ &module)
{
    using native_type = easyvr::control;
    pybind11::class_<native_type, easyvr::control_base, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_background_color_changed", &native_type::on_background_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_visible_changed", &native_type::on_visible_changed);
    python_control_binding::bind_event<native_type>(type, "on_enabled_changed", &native_type::on_enabled_changed);
    python_control_binding::bind_event<native_type>(type, "on_tab_index_changed", &native_type::on_tab_index_changed);
    python_control_binding::bind_event<native_type>(type, "on_moved", &native_type::on_moved);
    python_control_binding::bind_event<native_type>(type, "on_size_changed", &native_type::on_size_changed);
    python_control_binding::bind_event<native_type>(type, "on_pointer_enter", &native_type::on_pointer_enter);
    python_control_binding::bind_event<native_type>(type, "on_pointer_leave", &native_type::on_pointer_leave);
    python_control_binding::bind_event<native_type>(type, "on_pointer_move", &native_type::on_pointer_move);
    python_control_binding::bind_event<native_type>(type, "on_pointer_down", &native_type::on_pointer_down);
    python_control_binding::bind_event<native_type>(type, "on_pointer_up", &native_type::on_pointer_up);
    python_control_binding::bind_event<native_type>(type, "on_click", &native_type::on_click);
    python_control_binding::bind_event<native_type>(type, "on_scroll", &native_type::on_scroll);
    python_control_binding::bind_event<native_type>(type, "on_focus_in", &native_type::on_focus_in);
    python_control_binding::bind_event<native_type>(type, "on_focus_out", &native_type::on_focus_out);
    python_control_binding::bind_event<native_type>(type, "on_key_down", &native_type::on_key_down);
    python_control_binding::bind_event<native_type>(type, "on_key_up", &native_type::on_key_up);
    type.def("show", &native_type::show);
    type.def("hide", &native_type::hide);
    type.def("focus", &native_type::focus);
    type.def("activate", &native_type::activate);
}

void python_control_registration::bind_text_control(pybind11::module_ &module)
{
    using native_type = easyvr::text_control;
    pybind11::class_<native_type, easyvr::control, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "text_control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_foreground_color_changed", &native_type::on_foreground_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_font_changed", &native_type::on_font_changed);
}

void python_control_registration::bind_item_control(pybind11::module_ &module)
{
    using native_type = easyvr::item_control;
    pybind11::class_<native_type, easyvr::text_control, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "item_control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_item_list_changed", &native_type::on_item_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_selected_index_changed", &native_type::on_selected_index_changed);
    python_control_binding::bind_event<native_type>(type, "on_scroll_offset_changed", &native_type::on_scroll_offset_changed);
    python_control_binding::bind_event<native_type>(type, "on_row_height_changed", &native_type::on_row_height_changed);
    type.def_property("item_list", [](native_type &self) -> easyvr::item_collection &
    {
        return self.item_list;
    },

    [](native_type &self, const vector<u32string> &value_list)
    {
        self.set_item_list(value_list);
    },
    pybind11::return_value_policy::reference_internal);
    type.def("get_item_list", &native_type::get_item_list);
    type.def("set_item_list", &native_type::set_item_list);
}

void python_control_registration::bind_container_control(pybind11::module_ &module)
{
    using native_type = easyvr::container_control;
    pybind11::class_<native_type, easyvr::control, python_container_trampoline<native_type>, pybind11::smart_holder> type(module, "container_control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_control_added", &native_type::on_control_added);
    python_control_binding::bind_event<native_type>(type, "on_control_removed", &native_type::on_control_removed);
    type.def_property_readonly("control_list", [](native_type &self) -> easyvr::control_collection &
    {
        return self.get_control_list();
    },
    pybind11::return_value_policy::reference_internal);
    type.def("get_child_list", &native_type::get_child_list, pybind11::return_value_policy::reference_internal);
    type.def("get_active_child_list", &native_type::get_active_child_list, pybind11::return_value_policy::reference_internal);
}

void python_control_registration::bind_panel(pybind11::module_ &module)
{
    using native_type = easyvr::panel;
    pybind11::class_<native_type, easyvr::container_control, python_container_trampoline<native_type>, pybind11::smart_holder> type(module, "panel", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
}

void python_control_registration::bind_tabpage(pybind11::module_ &module)
{
    using native_type = easyvr::tabpage;
    pybind11::class_<native_type, easyvr::container_control, python_container_trampoline<native_type>, pybind11::smart_holder> type(module, "tabpage", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
}

void python_control_registration::bind_label(pybind11::module_ &module)
{
    using native_type = easyvr::label;
    pybind11::class_<native_type, easyvr::text_control, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "label", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
}

void python_control_registration::bind_button(pybind11::module_ &module)
{
    using native_type = easyvr::button;
    pybind11::class_<native_type, easyvr::text_control, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "button", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
}

void python_control_registration::bind_textbox(pybind11::module_ &module)
{
    using native_type = easyvr::textbox;
    pybind11::class_<native_type, easyvr::text_control, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "textbox", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
    python_control_binding::bind_event<native_type>(type, "on_read_only_changed", &native_type::on_read_only_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_max_length_changed", &native_type::on_max_length_changed);
    python_control_binding::bind_event<native_type>(type, "on_charset_changed", &native_type::on_charset_changed);
    python_control_binding::bind_event<native_type>(type, "on_multiline_changed", &native_type::on_multiline_changed);
    python_control_binding::bind_event<native_type>(type, "on_horizontal_scrollbar_visible_changed", &native_type::on_horizontal_scrollbar_visible_changed);
    python_control_binding::bind_event<native_type>(type, "on_vertical_scrollbar_visible_changed", &native_type::on_vertical_scrollbar_visible_changed);

    type.def_property("on_text_input", [](native_type &self)
    {
        return python_event_binding::get_event(self, "on_text_input", self.on_text_input);
    },

    [](native_type &self, easyvr::event_container<easyvr::event_data_t &> &value)
    {
        easyvr::REQUIRE(&self.on_text_input == &value, easyvr::error_key_t::property_type_mismatch);
    },
    pybind11::return_value_policy::reference_internal);

    type.def_property("on_composition_changed", [](native_type &self)
    {
        return python_event_binding::get_event(self, "on_composition_changed", self.on_composition_changed);
    },

    [](native_type &self, easyvr::event_container<easyvr::event_data_t &> &value)
    {
        easyvr::REQUIRE(&self.on_composition_changed == &value, easyvr::error_key_t::property_type_mismatch);
    },
    pybind11::return_value_policy::reference_internal);
    type.def("select", &native_type::select, pybind11::arg("start"), pybind11::arg("length") = 0u);
    type.def("set_selection", &native_type::set_selection);
    type.def("replace_selection", &native_type::replace_selection);
    type.def("replace_selected_text", &native_type::replace_selected_text);
    type.def("get_selected_text", &native_type::get_selected_text);
    type.def_property_readonly("selected_text", &native_type::get_selected_text);
}

void python_control_registration::bind_combobox(pybind11::module_ &module)
{
    using native_type = easyvr::combobox;
    pybind11::class_<native_type, easyvr::item_control, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "combobox", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_editable_changed", &native_type::on_editable_changed);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);

    type.def_property("on_text_input", [](native_type &self)
    {
        return python_event_binding::get_event(self, "on_text_input", self.on_text_input);
    },

    [](native_type &self, easyvr::event_container<easyvr::event_data_t &> &value)
    {
        easyvr::REQUIRE(&self.on_text_input == &value, easyvr::error_key_t::property_type_mismatch);
    },
    pybind11::return_value_policy::reference_internal);

    type.def_property("on_composition_changed", [](native_type &self)
    {
        return python_event_binding::get_event(self, "on_composition_changed", self.on_composition_changed);
    },

    [](native_type &self, easyvr::event_container<easyvr::event_data_t &> &value)
    {
        easyvr::REQUIRE(&self.on_composition_changed == &value, easyvr::error_key_t::property_type_mismatch);
    },
    pybind11::return_value_policy::reference_internal);
}

void python_control_registration::bind_listbox(pybind11::module_ &module)
{
    using native_type = easyvr::listbox;
    pybind11::class_<native_type, easyvr::item_control, python_control_trampoline<native_type>, pybind11::smart_holder> type(module, "listbox", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
}

void python_control_registration::bind_tabcontrol(pybind11::module_ &module)
{
    using native_type = easyvr::tabcontrol;
    pybind11::class_<native_type, easyvr::container_control, python_container_trampoline<native_type>, pybind11::smart_holder> type(module, "tabcontrol", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_selected_index_changed", &native_type::on_selected_index_changed);
    python_control_binding::bind_event<native_type>(type, "on_tab_position_changed", &native_type::on_tab_position_changed);
    python_control_binding::bind_event<native_type>(type, "on_tab_size_changed", &native_type::on_tab_size_changed);
    python_control_binding::bind_event<native_type>(type, "on_tab_font_changed", &native_type::on_tab_font_changed);
    python_control_binding::bind_event<native_type>(type, "on_tab_foreground_color_changed", &native_type::on_tab_foreground_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_tab_background_color_changed", &native_type::on_tab_background_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_selected_tab_foreground_color_changed", &native_type::on_selected_tab_foreground_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_selected_tab_background_color_changed", &native_type::on_selected_tab_background_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_page_added", &native_type::on_page_added);
    python_control_binding::bind_event<native_type>(type, "on_page_removed", &native_type::on_page_removed);
    python_control_binding::bind_event<native_type>(type, "on_page_text_changed", &native_type::on_page_text_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    type.def_property_readonly("tabpage_list", [](native_type &self) -> easyvr::tabpage_collection &
    {
        return self.tabpage_list;
    },
    pybind11::return_value_policy::reference_internal);
    type.def_property_readonly("selected_page", &native_type::get_selected_page, pybind11::return_value_policy::reference_internal);
}

void python_control_registration::bind_window(pybind11::module_ &module)
{
    using native_type = easyvr::window;
    pybind11::class_<native_type, easyvr::container_control, python_container_trampoline<native_type>, pybind11::smart_holder> type(module, "window", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_title_changed", &native_type::on_title_changed);
    python_control_binding::bind_event<native_type>(type, "on_title_foreground_color_changed", &native_type::on_title_foreground_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_title_background_color_changed", &native_type::on_title_background_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_title_font_changed", &native_type::on_title_font_changed);
    python_control_binding::bind_event<native_type>(type, "on_rotation_changed", &native_type::on_rotation_changed);
    python_control_binding::bind_event<native_type>(type, "on_reference_object_changed", &native_type::on_reference_object_changed);
    python_control_binding::bind_event<native_type>(type, "on_show_title_bar_changed", &native_type::on_show_title_bar_changed);
    python_control_binding::bind_event<native_type>(type, "on_tracking_mode_set_changed", &native_type::on_tracking_mode_set_changed);
    python_control_binding::bind_event<native_type>(type, "on_show_close_button_changed", &native_type::on_show_close_button_changed);
    python_control_binding::bind_event<native_type>(type, "on_movable_changed", &native_type::on_movable_changed);
    python_control_binding::bind_event<native_type>(type, "on_resizable_changed", &native_type::on_resizable_changed);
    python_control_binding::bind_event<native_type>(type, "on_load", &native_type::on_load);
    python_control_binding::bind_event<native_type>(type, "on_shown", &native_type::on_shown);
    python_control_binding::bind_event<native_type>(type, "on_hidden", &native_type::on_hidden);
    python_control_binding::bind_event<native_type>(type, "on_closing", &native_type::on_closing);
    python_control_binding::bind_event<native_type>(type, "on_closed", &native_type::on_closed);
    python_control_binding::bind_event<native_type>(type, "on_dialog_finished", &native_type::on_dialog_finished);
    python_control_binding::bind_event<native_type>(type, "on_render_failed", &native_type::on_render_failed);
    python_control_binding::bind_event<native_type>(type, "on_tracking_lost", &native_type::on_tracking_lost);
    python_control_binding::bind_event<native_type>(type, "on_tracking_restored", &native_type::on_tracking_restored);
    python_control_binding::bind_event<native_type>(type, "on_activated", &native_type::on_activated);
    python_control_binding::bind_event<native_type>(type, "on_deactivated", &native_type::on_deactivated);
    python_control_binding::bind_event<native_type>(type, "on_move_start", &native_type::on_move_start);
    python_control_binding::bind_event<native_type>(type, "on_move_end", &native_type::on_move_end);
    python_control_binding::bind_event<native_type>(type, "on_resize_start", &native_type::on_resize_start);
    python_control_binding::bind_event<native_type>(type, "on_resize_end", &native_type::on_resize_end);

    type.def("show", [](const shared_ptr<native_type> &self)
    {
        self->show();
    });

    type.def("hide", &native_type::hide);
    type.def("activate", &native_type::activate);

    type.def("close", [](native_type &self, pybind11::object result, bool force)
    {
        return self.close(python_property_binding::convert_to_json(result), force);
    },
    pybind11::arg("result") = pybind11::str("cancel"), pybind11::arg("force") = false);

    type.def("show_dialog", [](const shared_ptr<native_type> &self, native_type &owner)
    {
        return self->show_dialog(owner);
    },
    pybind11::arg("owner"), pybind11::keep_alive<0, 2>());
    type.def("set_size", &native_type::set_size);

    type.def("reparent", [](native_type &self, pybind11::object reference, bool keep_world)
    {
        self.reparent(python_property_binding::get_reference(reference), keep_world);
    },
    pybind11::arg("reference"), pybind11::arg("keep_world") = true);
    type.def("get_world_transform", &native_type::get_world_transform);
    type.def_property_readonly("closed", &native_type::get_closed);
    type.def_property_readonly("dialog_active", &native_type::get_dialog_active);
    type.def_property_readonly("physical_height", &native_type::get_physical_height);
    type.def_property("auxiliary", &native_type::get_auxiliary, &native_type::set_auxiliary);

    type.def_property_readonly("dialog_result", [](const native_type &self)
    {
        return python_property_binding::convert_from_json(self.get_dialog_result());
    });

    type.def_property_readonly("loaded", &native_type::get_loaded);
    type.def("get_loaded", &native_type::get_loaded);
}

void python_control_registration::bind_type_list(pybind11::module_ &module)
{
    bind_control_base(module);
    bind_control(module);
    bind_text_control(module);
    bind_item_control(module);
    bind_container_control(module);
    bind_panel(module);
    bind_tabpage(module);
    bind_label(module);
    bind_button(module);
    bind_textbox(module);
    bind_combobox(module);
    bind_listbox(module);
    bind_tabcontrol(module);
    bind_window(module);
}