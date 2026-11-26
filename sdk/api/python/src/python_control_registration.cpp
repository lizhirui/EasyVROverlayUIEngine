#include "python_control_registration.h"
#include "python_requirement.h"
#include "python_control_base_trampoline.h"
#include "python_collection_binding.h"
#include "python_protected_access.h"
#include "python_window_trampoline.h"
#include "python_treeview_trampoline.h"
#include "python_live_collection_binding.h"
#include "python_textbox_trampoline.h"
#include "python_text_control_trampoline.h"
#include "python_tabpage_trampoline.h"
#include "python_tabcontrol_trampoline.h"
#include "python_splitter_trampoline.h"
#include "python_slider_trampoline.h"
#include "python_scrollpanel_trampoline.h"
#include "python_screen_trampoline.h"
#include "python_radiobutton_trampoline.h"
#include "python_progressbar_trampoline.h"
#include "python_panel_trampoline.h"
#include "python_numericupdown_trampoline.h"
#include "python_listbox_trampoline.h"
#include "python_label_trampoline.h"
#include "easyvrui/control/rich_label.h"
#include "python_rich_label_trampoline.h"
#include "easyvrui/control/file_address_bar.h"
#include <pybind11/stl/filesystem.h>
#include "python_item_control_trampoline.h"
#include "python_image_trampoline.h"
#include "python_combobox_trampoline.h"
#include "python_checkbox_trampoline.h"
#include "python_button_trampoline.h"
#include "python_error.h"
#include "python_selection_trampoline.h"
#include "python_toolbar_binding.h"
#include "python_container_trampoline.h"
#include "python_control_binding.h"
#include "python_control_trampoline.h"
#include "python_event_binding.h"
#include "python_property_binding.h"
#include "drawing_image.h"
#include "easyvrui/common/error.h"
#include "easyvrui/control/button.h"
#include "easyvrui/control/checkbox.h"
#include "easyvrui/control/combobox.h"
#include "easyvrui/control/datetime_selector.h"
#include "easyvrui/control/container_control.h"
#include "easyvrui/control/control.h"
#include "easyvrui/control/control_base.h"
#include "easyvrui/control/control_collection.h"
#include "easyvrui/control/image.h"
#include "easyvrui/control/item_collection.h"
#include "easyvrui/control/item_control.h"
#include "easyvrui/control/selection_control.h"
#include "easyvrui/control/label.h"
#include "easyvrui/control/listbox.h"
#include "easyvrui/control/numericupdown.h"
#include "easyvrui/control/panel.h"
#include "easyvrui/control/progressbar.h"
#include "easyvrui/control/radiobutton.h"
#include "easyvrui/control/screen.h"
#include "easyvrui/control/scrollpanel.h"
#include "easyvrui/control/slider.h"
#include "easyvrui/control/splitter.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/toolbar.h"
#include "easyvrui/control/tabpage.h"
#include "easyvrui/control/tabpage_collection.h"
#include "easyvrui/control/text_control.h"
#include "easyvrui/control/textbox.h"
#include "easyvrui/control/treeview.h"
#include "easyvrui/control/window.h"
#include "easyvrui/event/event_container.h"
#include <Python.h>
#include <datetime.h>
#include <pybind11/functional.h>
#include <pybind11/stl.h>
#include <cstddef>
#include <memory>
#include <source_location>
#include <string>
#include <vector>

using namespace std;

void python_control_registration::bind_control_base(pybind11::module_ &module)
{
    using native_type = easyvrui::control_base;
    pybind11::class_<native_type, python_control_base_trampoline<native_type>, pybind11::smart_holder> type(module, "control_base", pybind11::dynamic_attr());

    type.def("__init__", [](pybind11::detail::value_and_holder &value, const u32string &name, const u32string &type)
    {
        if(Py_TYPE(value.inst) == value.type->type)
        {
            python_error::raise_error(pybind11::handle(PyExc_TypeError), "operation_failed", {}, easyvrui::error_diagnostic(std::source_location::current(), "Py_TYPE(value.inst) != value.type->type"));
        }

        value.value_ptr() = pybind11::detail::initimpl::construct_or_initialize<python_control_base_trampoline<native_type>>(name, type);
    },
    pybind11::detail::is_new_style_constructor(), pybind11::arg("name"), pybind11::arg("type"));
    python_control_binding::bind_event<native_type>(type, "on_disposed", &native_type::on_disposed);
    python_control_binding::bind_event<native_type>(type, "on_property_changed", &native_type::on_property_changed);
    python_control_binding::bind_event<native_type>(type, "on_tag_changed", &native_type::on_tag_changed);
    python_protected_access::mark_method(type, "on_controller_input");

    type.def_property("on_controller_input", [](native_type &self)
    {
        return python_event_binding::get_event(self, "on_controller_input", easyvrui::binding_support::get_controller_input_event(self));
    },

    [](native_type &self, easyvrui::event_container<easyvrui::controller_event_args_t> &value)
    {
        PYTHON_REQUIRE(&easyvrui::binding_support::get_controller_input_event(self) == &value, easyvrui::error_key_t::property_type_mismatch);
    });

    python_control_binding::bind_attribute<native_type>(type, "tag", &native_type::get_tag, &native_type::set_tag);
    type.def_property_readonly("name", &native_type::get_name);
    type.def_property_readonly("type", &native_type::get_type);
    type.def_property_readonly("disposed", &native_type::get_disposed);
    type.def_property_readonly("id", &native_type::get_id);
    type.def_property_readonly("parent", &native_type::get_parent, pybind11::return_value_policy::reference_internal);
    type.def("invalidate", &native_type::invalidate);
    type.def("dispose", &native_type::dispose);
    type.def("begin_invoke", &native_type::begin_invoke);
    python_control_binding::bind_input<native_type>(type);
    type.def("__getattribute__", &python_protected_access::get_attribute);
}

void python_control_registration::bind_control(pybind11::module_ &module)
{
    using native_type = easyvrui::control;
    using alias_type = python_control_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::control_base, alias_type, pybind11::smart_holder> type(module, "control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    type.def(pybind11::init_alias<const u32string &, const u32string &>(), pybind11::arg("name"), pybind11::arg("type"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_control_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "rect", &native_type::get_rect, &native_type::set_rect);
    python_control_binding::bind_attribute<native_type>(type, "background_color", &native_type::get_background_color, &native_type::set_background_color);
    python_control_binding::bind_attribute<native_type>(type, "tooltip_text", &native_type::get_tooltip_text, &native_type::set_tooltip_text);
    python_control_binding::bind_event<native_type>(type, "on_tooltip_text_changed", &native_type::on_tooltip_text_changed);
    python_control_binding::bind_attribute<native_type>(type, "visible", &native_type::get_visible, &native_type::set_visible);
    python_control_binding::bind_attribute<native_type>(type, "enabled", &native_type::get_enabled, &native_type::set_enabled);
    python_control_binding::bind_attribute<native_type>(type, "tab_index", &native_type::get_tab_index, &native_type::set_tab_index);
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
    python_control_binding::bind_event<native_type>(type, "on_viewport_changed", &native_type::on_viewport_changed);
    python_control_binding::bind_event<native_type>(type, "on_focus_in", &native_type::on_focus_in);
    python_control_binding::bind_event<native_type>(type, "on_focus_out", &native_type::on_focus_out);
    python_control_binding::bind_event<native_type>(type, "on_key_down", &native_type::on_key_down);
    python_control_binding::bind_event<native_type>(type, "on_key_up", &native_type::on_key_up);
    type.def("show", &native_type::show);
    type.def("hide", &native_type::hide);
    type.def("focus", &native_type::focus);
    type.def("activate", &native_type::activate);

    type.def_property_readonly("absolute_rectangle", [](const native_type &self)
    {
        return python_rect(self.get_absolute_rectangle());
    });

    type.def_property_readonly("focused", &native_type::get_focused);
    type.def_property_readonly("owning_window", &native_type::get_owning_window);
    python_control_binding::bind_input_rectangle<native_type>(type);
}

void python_control_registration::bind_text_control(pybind11::module_ &module)
{
    using native_type = easyvrui::text_control;
    using alias_type = python_text_control_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::control, alias_type, pybind11::smart_holder> type(module, "text_control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    type.def(pybind11::init_alias<const u32string &, const u32string &>(), pybind11::arg("name"), pybind11::arg("type"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_text_control_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "foreground_color", &native_type::get_foreground_color, &native_type::set_foreground_color);
    python_control_binding::bind_attribute<native_type>(type, "font", &native_type::get_font, &native_type::set_font);
    python_control_binding::bind_event<native_type>(type, "on_foreground_color_changed", &native_type::on_foreground_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_font_changed", &native_type::on_font_changed);
}

void python_control_registration::bind_selection_control(pybind11::module_ &module)
{
    using native_type = easyvrui::selection_control;
    using alias_type = python_selection_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "selection_control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    type.def(pybind11::init_alias<const u32string &, const u32string &>(), pybind11::arg("name"), pybind11::arg("type"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_selection_control_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "clear_selection_on_blank_click", &native_type::get_clear_selection_on_blank_click, &native_type::set_clear_selection_on_blank_click);
    python_control_binding::bind_event<native_type>(type, "on_clear_selection_on_blank_click_changed", &native_type::on_clear_selection_on_blank_click_changed);
    type.def("clear_selection", &native_type::clear_selection);

    type.def("is_blank_at", [](const native_type &self, double local_left, double local_top)
    {
        return self.native_type::is_blank_at(local_left, local_top);
    });
}

void python_control_registration::bind_item_control(pybind11::module_ &module)
{
    using native_type = easyvrui::item_control;
    using alias_type = python_item_control_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::selection_control, alias_type, pybind11::smart_holder> type(module, "item_control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    type.def(pybind11::init_alias<const u32string &, const u32string &>(), pybind11::arg("name"), pybind11::arg("type"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_item_control_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "selected_index", &native_type::get_selected_index, &native_type::set_selected_index);
    python_control_binding::bind_attribute<native_type>(type, "selected_item", &native_type::get_selected_item, nullptr);
    python_control_binding::bind_attribute<native_type>(type, "row_height", &native_type::get_row_height, &native_type::set_row_height);
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_item_list_changed", &native_type::on_item_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_selected_index_changed", &native_type::on_selected_index_changed);
    python_control_binding::bind_event<native_type>(type, "on_row_height_changed", &native_type::on_row_height_changed);
    type.def_property("item_list", [](native_type &self) -> easyvrui::item_collection &
    {
        return self.get_item_list();
    },

    [](native_type &self, const vector<u32string> &value_list)
    {
        self.get_item_list().assign(value_list);
    },
    pybind11::return_value_policy::reference_internal);
}

void python_control_registration::bind_container_control(pybind11::module_ &module)
{
    using native_type = easyvrui::container_control;
    using alias_type = python_container_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::control, alias_type, pybind11::smart_holder> type(module, "container_control", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    type.def(pybind11::init_alias<const u32string &, const u32string &>(), pybind11::arg("name"), pybind11::arg("type"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_container_control_protected<native_type, alias_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_control_added", &native_type::on_control_added);
    python_control_binding::bind_event<native_type>(type, "on_control_removed", &native_type::on_control_removed);

    auto get_control_list = [](pybind11::object owner)
    {
        auto &self = owner.cast<native_type &>();

        if(dynamic_cast<easyvrui::tabcontrol *>(&self))
        {
            python_error::raise_error(pybind11::handle(PyExc_RuntimeError), "page_list_required");
        }

        if(dynamic_cast<easyvrui::toolbar *>(&self))
        {
            throw pybind11::attribute_error("Toolbar entries are available through button_list");
        }

        return python_collection_binding::get_reference(owner, pybind11::cast(&self.get_control_list(), pybind11::return_value_policy::reference));
    };

    type.def_property_readonly("control_list", get_control_list);
    type.def_property_readonly("active_item_list", &native_type::get_active_item_list, pybind11::return_value_policy::reference_internal);
}

void python_control_registration::bind_panel(pybind11::module_ &module)
{
    using native_type = easyvrui::panel;
    using alias_type = python_panel_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::container_control, alias_type, pybind11::smart_holder> type(module, "panel", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_panel_protected<native_type, alias_type>(type);
}

void python_control_registration::bind_file_address_bar(pybind11::module_ &module)
{
    using native_type = easyvrui::file_address_bar;
    using alias_type = python_panel_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::panel, alias_type, pybind11::smart_holder> type(module, "file_address_bar", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &, shared_ptr<easyvrui::textbox>>(), pybind11::arg("name"), pybind11::arg("editor"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_panel_protected<native_type, alias_type>(type);
    type.def("configure_navigation", &native_type::configure_navigation, pybind11::arg("handler"), pybind11::arg("root_text") = U"", pybind11::arg("root_reader") = std::function<std::vector<std::filesystem::path>()>{});
    type.def("set_directory", &native_type::set_directory, pybind11::arg("path"));
    type.def("start_editing", &native_type::start_editing);
    type.def("submit_address", &native_type::submit_address);
}

void python_control_registration::bind_tabpage(pybind11::module_ &module)
{
    using native_type = easyvrui::tabpage;
    using alias_type = python_tabpage_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::container_control, alias_type, pybind11::smart_holder> type(module, "tabpage", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_tabpage_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "text", &native_type::get_text, &native_type::set_text);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
}

void python_control_registration::bind_label(pybind11::module_ &module)
{
    using native_type = easyvrui::label;
    using alias_type = python_label_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "label", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_label_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "text", &native_type::get_text, &native_type::set_text);
    python_control_binding::bind_attribute<native_type>(type, "multiline", &native_type::get_multiline, &native_type::set_multiline);
    python_control_binding::bind_attribute<native_type>(type, "horizontal_alignment", &native_type::get_horizontal_alignment, &native_type::set_horizontal_alignment);
    python_control_binding::bind_attribute<native_type>(type, "vertical_alignment", &native_type::get_vertical_alignment, &native_type::set_vertical_alignment);
    python_control_binding::bind_event<native_type>(type, "on_multiline_changed", &native_type::on_multiline_changed);
    python_control_binding::bind_event<native_type>(type, "on_horizontal_alignment_changed", &native_type::on_horizontal_alignment_changed);
    python_control_binding::bind_event<native_type>(type, "on_vertical_alignment_changed", &native_type::on_vertical_alignment_changed);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
}

void python_control_registration::bind_rich_label(pybind11::module_ &module)
{
    using native_type = easyvrui::rich_label;
    using alias_type = python_rich_label_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "rich_label", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_text_control_protected<native_type, alias_type>(type);

    type.def_property("rich_text_list", [](const native_type &item)
    {
        return item.get_rich_text_list();
    },
    &native_type::set_rich_text_list);
    python_control_binding::bind_attribute<native_type>(type, "multiline", &native_type::get_multiline, &native_type::set_multiline);
    python_control_binding::bind_attribute<native_type>(type, "horizontal_alignment", &native_type::get_horizontal_alignment, &native_type::set_horizontal_alignment);
    python_control_binding::bind_attribute<native_type>(type, "vertical_alignment", &native_type::get_vertical_alignment, &native_type::set_vertical_alignment);
    python_control_binding::bind_event<native_type>(type, "on_rich_text_list_changed", &native_type::on_rich_text_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_multiline_changed", &native_type::on_multiline_changed);
    python_control_binding::bind_event<native_type>(type, "on_horizontal_alignment_changed", &native_type::on_horizontal_alignment_changed);
    python_control_binding::bind_event<native_type>(type, "on_vertical_alignment_changed", &native_type::on_vertical_alignment_changed);
}

void python_control_registration::bind_button(pybind11::module_ &module)
{
    using native_type = easyvrui::button;
    using alias_type = python_button_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "button", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_button_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "text", &native_type::get_text, &native_type::set_text);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
}

void python_control_registration::bind_textbox(pybind11::module_ &module)
{
    using native_type = easyvrui::textbox;
    using alias_type = python_textbox_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "textbox", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_textbox_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "multiline", &native_type::get_multiline, &native_type::set_multiline);
    python_control_binding::bind_attribute<native_type>(type, "max_length", &native_type::get_max_length, &native_type::set_max_length);
    python_control_binding::bind_attribute<native_type>(type, "text", &native_type::get_text, &native_type::set_text);
    python_control_binding::bind_attribute<native_type>(type, "read_only", &native_type::get_read_only, &native_type::set_read_only);
    python_control_binding::bind_attribute<native_type>(type, "selectable", &native_type::get_selectable, &native_type::set_selectable);
    python_control_binding::bind_attribute<native_type>(type, "horizontal_scrollbar_visible", &native_type::get_horizontal_scrollbar_visible, &native_type::set_horizontal_scrollbar_visible);
    python_control_binding::bind_attribute<native_type>(type, "vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible, &native_type::set_vertical_scrollbar_visible);
    python_control_binding::bind_attribute<native_type>(type, "selection_start", &native_type::get_selection_start, &native_type::set_selection_start);
    python_control_binding::bind_attribute<native_type>(type, "selection_length", &native_type::get_selection_length, &native_type::set_selection_length);
    python_control_binding::bind_attribute<native_type>(type, "selected_text", &native_type::get_selected_text, &native_type::set_selected_text);
    python_control_binding::bind_attribute<native_type>(type, "horizontal_alignment", &native_type::get_horizontal_alignment, &native_type::set_horizontal_alignment);
    python_control_binding::bind_attribute<native_type>(type, "vertical_alignment", &native_type::get_vertical_alignment, &native_type::set_vertical_alignment);
    python_control_binding::bind_event<native_type>(type, "on_horizontal_alignment_changed", &native_type::on_horizontal_alignment_changed);
    python_control_binding::bind_event<native_type>(type, "on_vertical_alignment_changed", &native_type::on_vertical_alignment_changed);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
    python_control_binding::bind_event<native_type>(type, "on_read_only_changed", &native_type::on_read_only_changed);
    python_control_binding::bind_event<native_type>(type, "on_selectable_changed", &native_type::on_selectable_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_max_length_changed", &native_type::on_max_length_changed);
    python_control_binding::bind_event<native_type>(type, "on_multiline_changed", &native_type::on_multiline_changed);
    python_control_binding::bind_event<native_type>(type, "on_horizontal_scrollbar_visible_changed", &native_type::on_horizontal_scrollbar_visible_changed);
    python_control_binding::bind_event<native_type>(type, "on_vertical_scrollbar_visible_changed", &native_type::on_vertical_scrollbar_visible_changed);

    type.def_property("on_text_input", [](native_type &self)
    {
        return python_event_binding::get_event(self, "on_text_input", self.on_text_input);
    },

    [](native_type &self, easyvrui::event_container<easyvrui::text_input_event_args_t> &value)
    {
        PYTHON_REQUIRE(&self.on_text_input == &value, easyvrui::error_key_t::property_type_mismatch);
    },
    pybind11::return_value_policy::reference_internal);
    type.def("select", &native_type::select, pybind11::arg("start"), pybind11::arg("length") = 0u);
    type.def("undo", &native_type::undo);
    type.def("redo", &native_type::redo);
    type.def_property_readonly("can_undo", &native_type::get_can_undo);
    type.def_property_readonly("can_redo", &native_type::get_can_redo);
}

void python_control_registration::bind_datetime_selector(pybind11::module_ &module)
{
    using native_type = easyvrui::datetime_selector;
    using alias_type = python_control_trampoline<native_type>;
    PyDateTime_IMPORT;

    if(!PyDateTimeAPI)
    {
        throw pybind11::error_already_set();
    }

    pybind11::class_<native_type, easyvrui::control, alias_type, pybind11::smart_holder> type(module, "datetime_selector", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_control_protected<native_type, alias_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_datetime_changed", &native_type::on_datetime_changed);
    type.def_property("datetime", [](const native_type &self) -> pybind11::object
    {
        auto value = self.get_datetime();

        if(!value)
        {
            return pybind11::none();
        }

        auto result = PyDateTime_FromDateAndTime(value->year, value->month, value->day, value->hour, value->minute, value->second, 0);

        if(!result)
        {
            throw pybind11::error_already_set();
        }

        return pybind11::reinterpret_steal<pybind11::object>(result);
    },

    [](native_type &self, pybind11::handle value)
    {
        auto retained = pybind11::cast(&self, pybind11::return_value_policy::reference).cast<std::shared_ptr<native_type>>();

        if(value.is_none())
        {
            retained->set_datetime(std::nullopt);
            return;
        }

        auto *input = value.ptr();
        PYTHON_REQUIRE(PyDateTime_Check(input) != 0, easyvrui::error_key_t::property_type_mismatch, "datetime");
        retained->set_datetime(easyvrui::datetime_t{PyDateTime_GET_YEAR(input), static_cast<uint8_t>(PyDateTime_GET_MONTH(input)), static_cast<uint8_t>(PyDateTime_GET_DAY(input)), static_cast<uint8_t>(PyDateTime_DATE_GET_HOUR(input)), static_cast<uint8_t>(PyDateTime_DATE_GET_MINUTE(input)), static_cast<uint8_t>(PyDateTime_DATE_GET_SECOND(input))});
    });
}

void python_control_registration::bind_combobox(pybind11::module_ &module)
{
    using native_type = easyvrui::combobox;
    using alias_type = python_combobox_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::item_control, alias_type, pybind11::smart_holder> type(module, "combobox", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_combobox_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "dropdown_style", &native_type::get_dropdown_style, &native_type::set_dropdown_style);
    python_control_binding::bind_attribute<native_type>(type, "text", &native_type::get_text, &native_type::set_text);
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_dropdown_style_changed", &native_type::on_dropdown_style_changed);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
    python_control_binding::bind_attribute<native_type>(type, "dropped_down", &native_type::get_dropped_down, &native_type::set_dropped_down);

    type.def_property("on_text_input", [](native_type &self)
    {
        return python_event_binding::get_event(self, "on_text_input", self.on_text_input);
    },

    [](native_type &self, easyvrui::event_container<easyvrui::text_input_event_args_t> &value)
    {
        PYTHON_REQUIRE(&self.on_text_input == &value, easyvrui::error_key_t::property_type_mismatch);
    },
    pybind11::return_value_policy::reference_internal);
}

void python_control_registration::bind_listbox(pybind11::module_ &module)
{
    using native_type = easyvrui::listbox;
    using alias_type = python_listbox_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::item_control, alias_type, pybind11::smart_holder> type(module, "listbox", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_listbox_protected<native_type, alias_type>(type);
    python_control_binding::bind_selection<native_type>(type);
}

void python_control_registration::bind_tabcontrol(pybind11::module_ &module)
{
    using native_type = easyvrui::tabcontrol;
    using alias_type = python_tabcontrol_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::container_control, alias_type, pybind11::smart_holder> type(module, "tabcontrol", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_tabcontrol_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "selected_index", &native_type::get_selected_index, &native_type::set_selected_index);
    python_control_binding::bind_attribute<native_type>(type, "tab_position", &native_type::get_tab_position, &native_type::set_tab_position);
    python_control_binding::bind_attribute<native_type>(type, "tab_size", &native_type::get_tab_size, &native_type::set_tab_size);
    python_control_binding::bind_attribute<native_type>(type, "page_close_button_visible", &native_type::get_page_close_button_visible, &native_type::set_page_close_button_visible);
    python_control_binding::bind_attribute<native_type>(type, "tab_font", &native_type::get_tab_font, &native_type::set_tab_font);
    python_control_binding::bind_attribute<native_type>(type, "tab_foreground_color", &native_type::get_tab_foreground_color, &native_type::set_tab_foreground_color);
    python_control_binding::bind_attribute<native_type>(type, "tab_background_color", &native_type::get_tab_background_color, &native_type::set_tab_background_color);
    python_control_binding::bind_attribute<native_type>(type, "selected_tab_foreground_color", &native_type::get_selected_tab_foreground_color, &native_type::set_selected_tab_foreground_color);
    python_control_binding::bind_attribute<native_type>(type, "selected_tab_background_color", &native_type::get_selected_tab_background_color, &native_type::set_selected_tab_background_color);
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
    python_control_binding::bind_event<native_type>(type, "on_page_close", &native_type::on_page_close);
    python_control_binding::bind_event<native_type>(type, "on_page_close_button_visible_changed", &native_type::on_page_close_button_visible_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);

    type.def_property_readonly("page_list", [](pybind11::object owner)
    {
        auto &self = owner.cast<native_type &>();
        return python_collection_binding::get_reference(owner, pybind11::cast(&self.get_page_list(), pybind11::return_value_policy::reference));
    });

    type.def_property_readonly("selected_page", &native_type::get_selected_page, pybind11::return_value_policy::reference_internal);
    type.def("get_header_index_at", &native_type::get_header_index_at, pybind11::arg("left"), pybind11::arg("top"));
}

void python_control_registration::bind_window(pybind11::module_ &module)
{
    using native_type = easyvrui::window;
    using alias_type = python_window_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::container_control, alias_type, pybind11::smart_holder> type(module, "window", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_window_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "title", &native_type::get_title, &native_type::set_title);
    python_control_binding::bind_attribute<native_type>(type, "title_foreground_color", &native_type::get_title_foreground_color, &native_type::set_title_foreground_color);
    python_control_binding::bind_attribute<native_type>(type, "title_background_color", &native_type::get_title_background_color, &native_type::set_title_background_color);
    python_control_binding::bind_attribute<native_type>(type, "title_font", &native_type::get_title_font, &native_type::set_title_font);
    python_control_binding::bind_attribute<native_type>(type, "physical_scale", &native_type::get_physical_scale, &native_type::set_physical_scale);
    python_control_binding::bind_attribute<native_type>(type, "curvature", &native_type::get_curvature, &native_type::set_curvature);
    python_control_binding::bind_attribute<native_type>(type, "startup_position", &native_type::get_startup_position, &native_type::set_startup_position);
    python_control_binding::bind_attribute<native_type>(type, "curvature_adjustable", &native_type::get_curvature_adjustable, &native_type::set_curvature_adjustable);
    python_control_binding::bind_attribute<native_type>(type, "position", &native_type::get_position, &native_type::set_position);
    python_control_binding::bind_attribute<native_type>(type, "rotation", &native_type::get_rotation, &native_type::set_rotation);
    python_control_binding::bind_attribute<native_type>(type, "reference_object", &native_type::get_reference_object, &native_type::set_reference_object);
    python_control_binding::bind_attribute<native_type>(type, "show_title_bar", &native_type::get_show_title_bar, &native_type::set_show_title_bar);
    python_control_binding::bind_attribute<native_type>(type, "show_border", &native_type::get_show_border, &native_type::set_show_border);
    python_control_binding::bind_attribute<native_type>(type, "tracking_mode_set", &native_type::get_tracking_mode_set, &native_type::set_tracking_mode_set);
    python_control_binding::bind_attribute<native_type>(type, "show_close_button", &native_type::get_show_close_button, &native_type::set_show_close_button);
    python_control_binding::bind_attribute<native_type>(type, "movable", &native_type::get_movable, &native_type::set_movable);
    python_control_binding::bind_attribute<native_type>(type, "rotatable", &native_type::get_rotatable, &native_type::set_rotatable);
    python_control_binding::bind_attribute<native_type>(type, "resizable", &native_type::get_resizable, &native_type::set_resizable);
    python_control_binding::bind_attribute<native_type>(type, "scalable", &native_type::get_scalable, &native_type::set_scalable);
    python_control_binding::bind_event<native_type>(type, "on_title_changed", &native_type::on_title_changed);
    python_control_binding::bind_event<native_type>(type, "on_title_foreground_color_changed", &native_type::on_title_foreground_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_title_background_color_changed", &native_type::on_title_background_color_changed);
    python_control_binding::bind_event<native_type>(type, "on_title_font_changed", &native_type::on_title_font_changed);
    python_control_binding::bind_event<native_type>(type, "on_icon_changed", &native_type::on_icon_changed);

    auto get_icon = [](const native_type &self)
    {
        return const_pointer_cast<drawing_image>(self.get_icon());
    };

    type.def_property("icon", get_icon, &native_type::set_icon);

    type.def_static("get_default_icon", []()
    {
        return const_pointer_cast<drawing_image>(native_type::get_default_icon());
    });

    python_control_binding::bind_event<native_type>(type, "on_rotation_changed", &native_type::on_rotation_changed);
    python_control_binding::bind_event<native_type>(type, "on_curvature_changed", &native_type::on_curvature_changed);
    python_control_binding::bind_event<native_type>(type, "on_startup_position_changed", &native_type::on_startup_position_changed);
    python_control_binding::bind_event<native_type>(type, "on_curvature_adjustable_changed", &native_type::on_curvature_adjustable_changed);
    python_control_binding::bind_event<native_type>(type, "on_reference_object_changed", &native_type::on_reference_object_changed);
    python_control_binding::bind_event<native_type>(type, "on_show_title_bar_changed", &native_type::on_show_title_bar_changed);
    python_control_binding::bind_event<native_type>(type, "on_show_border_changed", &native_type::on_show_border_changed);
    python_control_binding::bind_event<native_type>(type, "on_tracking_mode_set_changed", &native_type::on_tracking_mode_set_changed);
    python_control_binding::bind_event<native_type>(type, "on_show_close_button_changed", &native_type::on_show_close_button_changed);
    python_control_binding::bind_event<native_type>(type, "on_movable_changed", &native_type::on_movable_changed);
    python_control_binding::bind_event<native_type>(type, "on_rotatable_changed", &native_type::on_rotatable_changed);
    python_control_binding::bind_event<native_type>(type, "on_resizable_changed", &native_type::on_resizable_changed);
    python_control_binding::bind_event<native_type>(type, "on_scalable_changed", &native_type::on_scalable_changed);
    python_control_binding::bind_event<native_type>(type, "on_load", &native_type::on_load);
    python_control_binding::bind_event<native_type>(type, "on_shown", &native_type::on_shown);
    python_control_binding::bind_event<native_type>(type, "on_global_pointer_down", &native_type::on_global_pointer_down);
    python_control_binding::bind_event<native_type>(type, "on_global_pointer_up", &native_type::on_global_pointer_up);
    python_control_binding::bind_event<native_type>(type, "on_hidden", &native_type::on_hidden);
    python_control_binding::bind_event<native_type>(type, "on_closing", &native_type::on_closing);
    python_control_binding::bind_event<native_type>(type, "on_closed", &native_type::on_closed);
    python_control_binding::bind_event<native_type>(type, "on_render_failed", &native_type::on_render_failed);
    python_control_binding::bind_event<native_type>(type, "on_tracking_lost", &native_type::on_tracking_lost);
    python_control_binding::bind_event<native_type>(type, "on_tracking_restored", &native_type::on_tracking_restored);
    python_control_binding::bind_event<native_type>(type, "on_activated", &native_type::on_activated);
    python_control_binding::bind_event<native_type>(type, "on_deactivated", &native_type::on_deactivated);
    python_control_binding::bind_event<native_type>(type, "on_move_start", &native_type::on_move_start);
    python_control_binding::bind_event<native_type>(type, "on_move_end", &native_type::on_move_end);
    python_control_binding::bind_event<native_type>(type, "on_resize_start", &native_type::on_resize_start);
    python_control_binding::bind_event<native_type>(type, "on_scale_start", &native_type::on_scale_start);
    python_control_binding::bind_event<native_type>(type, "on_resize_end", &native_type::on_resize_end);
    python_control_binding::bind_event<native_type>(type, "on_scale_end", &native_type::on_scale_end);
    python_control_binding::bind_event<native_type>(type, "on_curvature_adjust_start", &native_type::on_curvature_adjust_start);
    python_control_binding::bind_event<native_type>(type, "on_curvature_adjust_end", &native_type::on_curvature_adjust_end);

    type.def("show", [](const shared_ptr<native_type> &self)
    {
        self->show();
    });

    type.def("show_hidden", [](const shared_ptr<native_type> &self)
    {
        self->show_hidden();
    });

    type.def("hide", &native_type::hide);
    type.def("activate", &native_type::activate);
    type.def("close", &native_type::close, pybind11::arg("force").noconvert() = false);
    type.def("show_dialog", &native_type::show_dialog, pybind11::arg("owner_window"), pybind11::call_guard<pybind11::gil_scoped_release>());
    type.def("set_size", &native_type::set_size);

    type.def("reparent", [](native_type &self, pybind11::object reference, bool keep_world)
    {
        self.reparent(python_property_binding::get_reference(reference), keep_world);
    },
    pybind11::arg("reference"), pybind11::arg("keep_world") = false);
    type.def("is_tracking_available", &native_type::get_is_tracking_available, pybind11::arg("mode"));
    type.def_property_readonly("world_transform", &native_type::get_world_transform);
    type.def_property_readonly("closed", &native_type::get_closed);
    type.def_property_readonly("physical_width", &native_type::get_physical_width);
    type.def_property_readonly("physical_height", &native_type::get_physical_height);
    type.def_property("auxiliary", &native_type::get_auxiliary, &native_type::set_auxiliary);
    python_control_binding::bind_attribute<native_type>(type, "dialog_result", &native_type::get_dialog_result, &native_type::set_dialog_result);
    type.def_property_readonly("loaded", &native_type::get_loaded);
    type.def("center_at_view", &native_type::center_at_view);
}

void python_control_registration::bind_checkbox(pybind11::module_ &module)
{
    using native_type = easyvrui::checkbox;
    using alias_type = python_checkbox_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "checkbox", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_checkbox_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "text", &native_type::get_text, &native_type::set_text);
    python_control_binding::bind_attribute<native_type>(type, "checked", &native_type::get_checked, &native_type::set_checked);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
    python_control_binding::bind_event<native_type>(type, "on_checked_changed", &native_type::on_checked_changed);
}

void python_control_registration::bind_radiobutton(pybind11::module_ &module)
{
    using native_type = easyvrui::radiobutton;
    using alias_type = python_radiobutton_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "radiobutton", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_radiobutton_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "text", &native_type::get_text, &native_type::set_text);
    python_control_binding::bind_attribute<native_type>(type, "checked", &native_type::get_checked, &native_type::set_checked);
    python_control_binding::bind_event<native_type>(type, "on_text_changed", &native_type::on_text_changed);
    python_control_binding::bind_event<native_type>(type, "on_checked_changed", &native_type::on_checked_changed);
}

void python_control_registration::bind_numericupdown(pybind11::module_ &module)
{
    using native_type = easyvrui::numericupdown;
    using alias_type = python_numericupdown_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::text_control, alias_type, pybind11::smart_holder> type(module, "numericupdown", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_numericupdown_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "value", &native_type::get_value, &native_type::set_value);
    python_control_binding::bind_attribute<native_type>(type, "minimum", &native_type::get_minimum, &native_type::set_minimum);
    python_control_binding::bind_attribute<native_type>(type, "maximum", &native_type::get_maximum, &native_type::set_maximum);
    python_control_binding::bind_attribute<native_type>(type, "step", &native_type::get_step, &native_type::set_step);
    python_control_binding::bind_attribute<native_type>(type, "decimal_places", &native_type::get_decimal_places, &native_type::set_decimal_places);
    python_control_binding::bind_event<native_type>(type, "on_value_changed", &native_type::on_value_changed);
    python_control_binding::bind_event<native_type>(type, "on_minimum_changed", &native_type::on_minimum_changed);
    python_control_binding::bind_event<native_type>(type, "on_maximum_changed", &native_type::on_maximum_changed);
    python_control_binding::bind_event<native_type>(type, "on_step_changed", &native_type::on_step_changed);
    python_control_binding::bind_event<native_type>(type, "on_decimal_places_changed", &native_type::on_decimal_places_changed);
}

void python_control_registration::bind_slider(pybind11::module_ &module)
{
    using native_type = easyvrui::slider;
    using alias_type = python_slider_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::control, alias_type, pybind11::smart_holder> type(module, "slider", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_slider_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "minimum", &native_type::get_minimum, &native_type::set_minimum);
    python_control_binding::bind_attribute<native_type>(type, "maximum", &native_type::get_maximum, &native_type::set_maximum);
    python_control_binding::bind_attribute<native_type>(type, "value", &native_type::get_value, &native_type::set_value);
    python_control_binding::bind_attribute<native_type>(type, "orientation", &native_type::get_orientation, &native_type::set_orientation);
    python_control_binding::bind_event<native_type>(type, "on_minimum_changed", &native_type::on_minimum_changed);
    python_control_binding::bind_event<native_type>(type, "on_maximum_changed", &native_type::on_maximum_changed);
    python_control_binding::bind_event<native_type>(type, "on_value_changed", &native_type::on_value_changed);
    python_control_binding::bind_event<native_type>(type, "on_orientation_changed", &native_type::on_orientation_changed);
    python_control_binding::bind_event<native_type>(type, "on_drag_start", &native_type::on_drag_start);
    python_control_binding::bind_event<native_type>(type, "on_drag_end", &native_type::on_drag_end);
}

void python_control_registration::bind_progressbar(pybind11::module_ &module)
{
    using native_type = easyvrui::progressbar;
    using alias_type = python_progressbar_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::control, alias_type, pybind11::smart_holder> type(module, "progressbar", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_progressbar_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "minimum", &native_type::get_minimum, &native_type::set_minimum);
    python_control_binding::bind_attribute<native_type>(type, "maximum", &native_type::get_maximum, &native_type::set_maximum);
    python_control_binding::bind_attribute<native_type>(type, "value", &native_type::get_value, &native_type::set_value);
    python_control_binding::bind_event<native_type>(type, "on_minimum_changed", &native_type::on_minimum_changed);
    python_control_binding::bind_event<native_type>(type, "on_maximum_changed", &native_type::on_maximum_changed);
    python_control_binding::bind_event<native_type>(type, "on_value_changed", &native_type::on_value_changed);
}

void python_control_registration::bind_treeview(pybind11::module_ &module)
{
    using easyvrui::tree_node;
    using easyvrui::tree_node_collection;
    pybind11::class_<tree_node, shared_ptr<tree_node>> node(module, "tree_node");
    python_live_collection_binding::bind<tree_node_collection, shared_ptr<tree_node>, tree_node>(module, "tree_node_collection");
    node.def(pybind11::init<u32string, bool, u32string>(), pybind11::arg("text") = U"", pybind11::arg("expanded") = false, pybind11::arg("tag") = U"")
    .def_property("text", &tree_node::get_text, &tree_node::set_text)
    .def_property("tag", &tree_node::get_tag, &tree_node::set_tag)
    .def_property("expanded", &tree_node::get_expanded, &tree_node::set_expanded)
    .def("expand", &tree_node::expand)
    .def("collapse", &tree_node::collapse)

    .def_property_readonly("parent", [](const tree_node &item)
    {
        auto parent = item.get_parent();
        return parent ? parent->weak_from_this().lock() : shared_ptr<tree_node>{};
    })

    .def_property("node_list", [](pybind11::object owner)
    {
        auto &item = owner.cast<tree_node &>();
        return python_collection_binding::get_reference(owner, pybind11::cast(&item.get_node_list(), pybind11::return_value_policy::reference));
    },

    [](tree_node &self, vector<shared_ptr<tree_node>> value)
    {
        self.get_node_list().assign(move(value));
    });

    using native_type = easyvrui::treeview;
    using alias_type = python_treeview_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::selection_control, alias_type, pybind11::smart_holder> type(module, "treeview", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_protected_access::mark_public(type, "row_height");
    python_protected_access::mark_public(type, "vertical_scrollbar_visible");
    python_control_binding::bind_selection_control_protected<native_type, alias_type>(type);

    type.def_property("selected_node", [](const native_type &self)
    {
        auto node = self.get_selected_node();
        return node ? node->weak_from_this().lock() : shared_ptr<tree_node>{};
    },
    &native_type::set_selected_node);
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_node_list_changed", &native_type::on_node_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_node_expanded", &native_type::on_node_expanded);
    python_control_binding::bind_event<native_type>(type, "on_node_collapsed", &native_type::on_node_collapsed);
    python_control_binding::bind_event<native_type>(type, "on_node_activated", &native_type::on_node_activated);

    type.def_property("node_list", [](pybind11::object owner)
    {
        auto &item = owner.cast<native_type &>();
        return python_collection_binding::get_reference(owner, pybind11::cast(&item.get_node_list(), pybind11::return_value_policy::reference));
    },

    [](native_type &self, vector<shared_ptr<tree_node>> value)
    {
        self.get_node_list().assign(move(value));
    });

    type.def_property_readonly("row_height", &native_type::get_row_height);
    type.def_property_readonly("vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible);
}

void python_control_registration::bind_scrollpanel(pybind11::module_ &module)
{
    using native_type = easyvrui::scrollpanel;
    using alias_type = python_scrollpanel_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::container_control, alias_type, pybind11::smart_holder> type(module, "scrollpanel", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_scrollpanel_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "horizontal_scrollbar_visible", &native_type::get_horizontal_scrollbar_visible, &native_type::set_horizontal_scrollbar_visible);
    python_control_binding::bind_attribute<native_type>(type, "vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible, &native_type::set_vertical_scrollbar_visible);
    python_control_binding::bind_event<native_type>(type, "on_horizontal_scrollbar_visible_changed", &native_type::on_horizontal_scrollbar_visible_changed);
    python_control_binding::bind_event<native_type>(type, "on_vertical_scrollbar_visible_changed", &native_type::on_vertical_scrollbar_visible_changed);
}

void python_control_registration::bind_image(pybind11::module_ &module)
{
    using native_type = easyvrui::image;
    using alias_type = python_image_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::control, alias_type, pybind11::smart_holder> type(module, "image", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_image_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "stretch_mode", &native_type::get_stretch_mode, &native_type::set_stretch_mode);
    python_control_binding::bind_event<native_type>(type, "on_source_changed", &native_type::on_source_changed);
    python_control_binding::bind_event<native_type>(type, "on_stretch_mode_changed", &native_type::on_stretch_mode_changed);
    python_control_binding::bind_event<native_type>(type, "on_source_unavailable", &native_type::on_source_unavailable);

    auto read_source = [](const native_type &self)
    {
        return const_pointer_cast<drawing_image>(self.get_source());
    };

    type.def_property("source", read_source, &native_type::set_source);
}

void python_control_registration::bind_splitter(pybind11::module_ &module)
{
    using native_type = easyvrui::splitter;
    using alias_type = python_splitter_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::container_control, alias_type, pybind11::smart_holder> type(module, "splitter", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_splitter_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "orientation", &native_type::get_orientation, &native_type::set_orientation);
    python_control_binding::bind_attribute<native_type>(type, "split_position", &native_type::get_split_position, &native_type::set_split_position);
    python_control_binding::bind_event<native_type>(type, "on_orientation_changed", &native_type::on_orientation_changed);
    python_control_binding::bind_event<native_type>(type, "on_split_position_changed", &native_type::on_split_position_changed);
    python_control_binding::bind_event<native_type>(type, "on_split_start", &native_type::on_split_start);
    python_control_binding::bind_event<native_type>(type, "on_split_end", &native_type::on_split_end);
}

void python_control_registration::bind_screen(pybind11::module_ &module)
{
    using native_type = easyvrui::screen;
    using alias_type = python_screen_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::control, alias_type, pybind11::smart_holder> type(module, "screen", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_screen_protected<native_type, alias_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "screen_id", &native_type::get_screen_id, &native_type::set_screen_id);
    python_control_binding::bind_attribute<native_type>(type, "accept_pointer", &native_type::get_accept_pointer, &native_type::set_accept_pointer);
    python_control_binding::bind_attribute<native_type>(type, "accept_keyboard", &native_type::get_accept_keyboard, &native_type::set_accept_keyboard);
    python_control_binding::bind_attribute<native_type>(type, "enable_virtual_keyboard", &native_type::get_enable_virtual_keyboard, &native_type::set_enable_virtual_keyboard);
    python_control_binding::bind_attribute<native_type>(type, "enable_ime", &native_type::get_enable_ime, &native_type::set_enable_ime);
    python_control_binding::bind_event<native_type>(type, "on_screen_id_changed", &native_type::on_screen_id_changed);
    python_control_binding::bind_event<native_type>(type, "on_accept_pointer_changed", &native_type::on_accept_pointer_changed);
    python_control_binding::bind_event<native_type>(type, "on_accept_keyboard_changed", &native_type::on_accept_keyboard_changed);
    python_control_binding::bind_event<native_type>(type, "on_enable_virtual_keyboard_changed", &native_type::on_enable_virtual_keyboard_changed);
    python_control_binding::bind_event<native_type>(type, "on_enable_ime_changed", &native_type::on_enable_ime_changed);
    python_control_binding::bind_event<native_type>(type, "on_screen_unavailable", &native_type::on_screen_unavailable);
    python_control_binding::bind_event<native_type>(type, "on_screen_restored", &native_type::on_screen_restored);
    type.def_property_readonly("screen_available", &native_type::get_screen_available);
    type.def_property_readonly("capture_frame_rate", &native_type::get_capture_frame_rate);
    type.def_property_readonly("render_frame_rate", &native_type::get_render_frame_rate);
    python_control_binding::bind_event<native_type>(type, "on_capture_frame_rate_changed", &native_type::on_capture_frame_rate_changed);
    python_control_binding::bind_event<native_type>(type, "on_render_frame_rate_changed", &native_type::on_render_frame_rate_changed);
}

void python_control_registration::bind_type_list(pybind11::module_ &module)
{
    pybind11::enum_<easyvrui::horizontal_alignment_t>(module, "horizontal_alignment")
    .value("left", easyvrui::horizontal_alignment_t::left)
    .value("center", easyvrui::horizontal_alignment_t::center)
    .value("right", easyvrui::horizontal_alignment_t::right);
    pybind11::enum_<easyvrui::vertical_alignment_t>(module, "vertical_alignment")
    .value("top", easyvrui::vertical_alignment_t::top)
    .value("center", easyvrui::vertical_alignment_t::center)
    .value("bottom", easyvrui::vertical_alignment_t::bottom);
    pybind11::enum_<easyvrui::orientation_t>(module, "orientation")
    .value("horizontal", easyvrui::orientation_t::horizontal)
    .value("vertical", easyvrui::orientation_t::vertical);
    pybind11::enum_<easyvrui::image_stretch_mode_t>(module, "image_stretch_mode")
    .value("fill", easyvrui::image_stretch_mode_t::fill)
    .value("contain", easyvrui::image_stretch_mode_t::contain)
    .value("cover", easyvrui::image_stretch_mode_t::cover)
    .value("none", easyvrui::image_stretch_mode_t::none);
    pybind11::enum_<easyvrui::combobox_dropdown_style_t>(module, "combobox_dropdown_style")
    .value("dropdown", easyvrui::combobox_dropdown_style_t::dropdown)
    .value("dropdown_list", easyvrui::combobox_dropdown_style_t::dropdown_list);
    bind_control_base(module);
    bind_control(module);
    bind_text_control(module);
    bind_selection_control(module);
    bind_item_control(module);
    bind_container_control(module);
    bind_panel(module);
    bind_tabpage(module);
    bind_label(module);
    bind_rich_label(module);
    bind_button(module);
    bind_textbox(module);
    bind_file_address_bar(module);
    bind_combobox(module);
    bind_datetime_selector(module);
    bind_listbox(module);
    bind_tabcontrol(module);
    bind_window(module);
    bind_checkbox(module);
    bind_radiobutton(module);
    bind_numericupdown(module);
    bind_slider(module);
    bind_progressbar(module);
    bind_treeview(module);
    bind_scrollpanel(module);
    bind_image(module);
    bind_splitter(module);
    bind_screen(module);
    python_toolbar_binding::bind_type_list(module);
}