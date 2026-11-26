#include "python_listview_binding.h"
#include "python_control_binding.h"
#include "python_grid_binding.h"
#include "python_listview_trampoline.h"
#include "python_live_collection_binding.h"
#include "drawing_image.h"
#include "easyvrui/control/listview.h"
#include <pybind11/stl.h>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;

void python_listview_binding::bind_type_list(pybind11::module_ &module)
{
    using easyvrui::listview_cell_collection;
    using easyvrui::listview_column;
    using easyvrui::listview_column_collection;
    using easyvrui::listview_item;
    using easyvrui::listview_item_collection;
    pybind11::class_<listview_column, shared_ptr<listview_column>> column(module, "listview_column");

    column.def(pybind11::init([](const u32string &text, pybind11::handle width)
    {
        return make_shared<listview_column>(text, python_grid_binding::get_column_width(width));
    }),
    pybind11::arg("text") = U"", pybind11::arg("width") = listview_column::DEFAULT_WIDTH)
    .def_property("text", &listview_column::get_text, &listview_column::set_text)

    .def_property("width", &listview_column::get_width, [](listview_column &self, pybind11::handle width)
    {
        self.set_width(python_grid_binding::get_column_width(width));
    });

    pybind11::class_<listview_item, shared_ptr<listview_item>> item(module, "listview_item");
    auto cell = python_live_collection_binding::bind<listview_cell_collection, u32string, u32string>(module, "listview_cell_collection");
    python_live_collection_binding::bind_cell_edit<listview_cell_collection, u32string>(cell);
    python_live_collection_binding::bind<listview_item_collection, shared_ptr<listview_item>, listview_item>(module, "listview_item_collection");
    python_live_collection_binding::bind<listview_column_collection, shared_ptr<listview_column>, listview_column>(module, "listview_column_collection");
    item.def(pybind11::init<vector<u32string>, shared_ptr<const drawing_image>, u32string>(), pybind11::arg("cell_list") = vector<u32string>{}, pybind11::arg("icon") = nullptr, pybind11::arg("tag") = U"").def_property("icon", &listview_item::get_icon, &listview_item::set_icon).def_property("tag", &listview_item::get_tag, &listview_item::set_tag)

    .def_property("cell_list", [](pybind11::object owner)
    {
        auto &self = owner.cast<listview_item &>();
        return python_collection_binding::get_reference(owner, pybind11::cast(&self.get_cell_list(), pybind11::return_value_policy::reference));
    },

    [](listview_item &self, vector<u32string> value)
    {
        self.get_cell_list().assign(move(value));
    });

    using native_type = easyvrui::listview;
    using alias_type = python_listview_trampoline<native_type>;
    pybind11::class_<native_type, easyvrui::selection_control, alias_type, pybind11::smart_holder> type(module, "listview", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_selection_control_protected<native_type, alias_type>(type);
    python_control_binding::bind_base_method<native_type, alias_type>(type, "get_item_index_at", &alias_type::call_base_get_item_index_at, pybind11::arg("left"), pybind11::arg("top"));
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_attribute<native_type>(type, "selected_index", &native_type::get_selected_index, &native_type::set_selected_index);
    python_control_binding::bind_attribute<native_type>(type, "multi_select", &native_type::get_multi_select, &native_type::set_multi_select);
    python_control_binding::bind_attribute<native_type>(type, "row_height", &native_type::get_row_height, &native_type::set_row_height);
    python_control_binding::bind_attribute<native_type>(type, "header_height", &native_type::get_header_height, &native_type::set_header_height);
    python_control_binding::bind_event<native_type>(type, "on_column_list_changed", &native_type::on_column_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_column_width_changed", &native_type::on_column_width_changed);
    python_control_binding::bind_event<native_type>(type, "on_column_click", &native_type::on_column_click);
    python_control_binding::bind_event<native_type>(type, "on_item_list_changed", &native_type::on_item_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_selection_changed", &native_type::on_selection_changed);
    python_control_binding::bind_event<native_type>(type, "on_row_double_click", &native_type::on_row_double_click);
    python_control_binding::bind_event<native_type>(type, "on_row_height_changed", &native_type::on_row_height_changed);
    python_control_binding::bind_event<native_type>(type, "on_header_height_changed", &native_type::on_header_height_changed);

    type.def_property("selected_item", [](const native_type &self)
    {
        auto item = self.get_selected_item();
        return item ? self.get_item_list()[self.get_item_list().get_index(*item)] : shared_ptr<listview_item>{};
    },
    &native_type::set_selected_item)
    .def_property_readonly("selected_item_list", &native_type::get_selected_item_list)

    .def_property("column_list", [](pybind11::object owner)
    {
        auto &item = owner.cast<native_type &>();
        return python_collection_binding::get_reference(owner, pybind11::cast(&item.get_column_list(), pybind11::return_value_policy::reference));
    },

    [](native_type &self, vector<shared_ptr<listview_column>> value)
    {
        self.get_column_list().assign(move(value));
    })

    .def_property("item_list", [](pybind11::object owner)
    {
        auto &item = owner.cast<native_type &>();
        return python_collection_binding::get_reference(owner, pybind11::cast(&item.get_item_list(), pybind11::return_value_policy::reference));
    },

    [](native_type &self, vector<shared_ptr<listview_item>> value)
    {
        self.get_item_list().assign(move(value));
    })

    .def_property_readonly("visible_row_count", &native_type::get_visible_row_count)
    .def_property_readonly("vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible)
    .def_property_readonly("horizontal_scrollbar_visible", &native_type::get_horizontal_scrollbar_visible)
    .def("select_item", &native_type::select_item, pybind11::arg("index"), pybind11::arg("extend") = false, pybind11::arg("toggle") = false);
}