#include "designer_control_registry.h"
#include "design_property_map.h"
#include "application_support.h"
#include "designer_blank_preview.h"
#include "designer_preview_window.h"
#include "designer_toolbox_icon.h"
#include "designer_error.h"
#include "easyvrui/render/render_style.h"
#include <easyvrui.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <memory>
#include <numbers>
#include <initializer_list>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <unordered_map>
#include <variant>
#include <vector>

using namespace std;
using namespace easyvrui;

class designer_control_registry::definition_builder
{
    public:
        static u32string get_runtime_collection_summary(const control &item, const u32string &name)
        {
            uint64_t count = 0u;

            if(auto table = dynamic_cast<const grid *>(&item))
            {
                count = (name == U"column_list") ? static_cast<uint64_t>(table->get_column_list().size()) : table->get_row_count();
            }
            else if(auto list = dynamic_cast<const listview *>(&item))
            {
                count = static_cast<uint64_t>((name == U"column_list") ? list->get_column_list().get_size() : list->get_item_list().get_size());
            }
            else if(auto tabs = dynamic_cast<const tabcontrol *>(&item))
            {
                count = static_cast<uint64_t>(tabs->get_page_list().get_size());
            }
            else if(auto tree = dynamic_cast<const treeview *>(&item))
            {
                count = static_cast<uint64_t>(tree->get_node_list().get_size());
            }
            else if(auto bar = dynamic_cast<const toolbar *>(&item))
            {
                count = static_cast<uint64_t>(bar->get_button_list().get_size());
            }
            else if(auto menu = dynamic_cast<const menu_container *>(&item))
            {
                count = static_cast<uint64_t>(menu->get_control_list().get_size());
            }

            return form_designer_support::convert_str_to_u32str(to_string(count));
        }

        template <typename native_type, typename getter_type, typename setter_type>
        static designer_property_definition_t make_property(const u32string &name, designer_value_type_t type, designer_editor_type_t editor, getter_type getter, setter_type setter, designer_property_role_t role = designer_property_role_t::none)
        {
            using value_type = remove_cvref_t<invoke_result_t<getter_type, const native_type &>>;
            designer_property_definition_t result;
            result.name = name;
            result.type = type;
            result.editor = editor;
            result.role = role;
            result.value_index = design_property_value_t(value_type{}).index();

            result.getter = [getter](const control &item)
            {
                return design_property_value_t(invoke(getter, dynamic_cast<const native_type &>(item)));
            };

            if constexpr(is_same_v<setter_type, nullptr_t>)
            {
                result.read_only = true;
                result.persisted = false;
            }
            else
            {
                result.setter_name = U"set_" + name;

                result.setter = [setter](control &item, const design_property_value_t &value)
                {
                    invoke(setter, dynamic_cast<native_type &>(item), get<value_type>(value));
                };
            }

            if(type == designer_value_type_t::boolean)
            {
                result.choice_list[""] = {true, false};
            }

            if(editor == designer_editor_type_t::font)
            {
                result.action = U"choose_font";
            }

            return result;
        }

        template <typename control_type, typename enum_type>
        static designer_property_definition_t make_enum_property(const u32string &name, const string &enum_name, enum_type (control_type::*getter)() const, void (control_type::*setter)(enum_type), initializer_list<pair<enum_type, u32string>> value_list)
        {
            vector<pair<enum_type, u32string>> choice_list(value_list);
            designer_property_definition_t result;
            result.name = name;
            result.type = designer_value_type_t::text;
            result.editor = designer_editor_type_t::choice;
            result.value_index = design_property_value_t(u32string{}).index();
            result.setter_name = U"set_" + name;
            result.enum_type = enum_name;

            for(const auto &entry : choice_list)
            {
                result.choice_list[""].emplace_back(entry.second);
            }

            result.getter = [getter, choice_list](const control &item) -> design_property_value_t
            {
                auto value = invoke(getter, dynamic_cast<const control_type &>(item));

                for(const auto &[candidate, text] : choice_list)
                {
                    if(candidate == value)
                    {
                        return text;
                    }
                }

                throw designer_error(U"designer_export_property", "enum_value_is_valid");
            };

            result.setter = [setter, choice_list](control &item, const design_property_value_t &value)
            {
                const auto &text = get<u32string>(value);

                for(const auto &[candidate, choice] : choice_list)
                {
                    if(choice == text)
                    {
                        invoke(setter, dynamic_cast<control_type &>(item), candidate);
                        return;
                    }
                }

                throw designer_error(U"designer_export_property", "enum_value_is_valid");
            };

            return result;
        }

        static designer_property_definition_t make_collection(const u32string &name, const u32string &action)
        {
            designer_property_definition_t result;
            result.name = name;
            result.type = designer_value_type_t::collection;
            result.editor = designer_editor_type_t::collection;
            result.value_index = design_property_value_t(u32string{}).index();
            result.persisted = false;
            result.action = action;

            result.getter = [](const control &)
            {
                return design_property_value_t(u32string(U"..."));
            };

            return result;
        }

        static designer_property_definition_t make_asset(bool image_asset)
        {
            designer_property_definition_t result;
            result.name = image_asset ? U"image" : U"icon";
            result.role = designer_property_role_t::asset;
            result.type = image_asset ? designer_value_type_t::image : designer_value_type_t::icon;
            result.editor = image_asset ? designer_editor_type_t::image : designer_editor_type_t::icon;
            result.value_index = design_property_value_t(u32string{}).index();
            result.setter_name = image_asset ? U"set_source" : U"set_icon";
            result.action = image_asset ? U"choose_image" : U"choose_icon";

            result.getter = [image_asset](const control &item)
            {
                if(image_asset)
                {
                    return design_property_value_t(u32string{});
                }

                const auto *surface = dynamic_cast<const window *>(&item);
                auto icon = surface ? surface->get_icon() : dynamic_cast<const menuitem &>(item).get_icon();
                return design_property_value_t(icon ? form_designer_support::convert_str_to_u32str(form_designer_support::encode_base64(icon->encode_ico())) : u32string{});
            };

            result.setter = [image_asset](control &item, const design_property_value_t &value)
            {
                const auto &text = get<u32string>(value);
                shared_ptr<const drawing_image> decoded;

                if(!text.empty())
                {
                    auto data = form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(text));
                    decoded = image_asset ? drawing_image::load_memory(data) : drawing_image::load_ico(data);
                }

                if(image_asset)
                {
                    dynamic_cast<image &>(item).set_source(decoded);
                }
                else if(auto surface = dynamic_cast<window *>(&item))
                {
                    surface->set_icon(decoded);
                }
                else
                {
                    dynamic_cast<menuitem &>(item).set_icon(decoded);
                }
            };

            return result;
        }

        static vector<designer_property_definition_t> get_control_base_list()
        {
            auto name = make_property<control>(U"name", designer_value_type_t::text, designer_editor_type_t::text, &control::get_name, nullptr, designer_property_role_t::identity);
            name.read_only = false;
            auto tag = make_property<control>(U"tag", designer_value_type_t::text, designer_editor_type_t::text, &control::get_tag, &control::set_tag);
            return {move(name), move(tag)};
        }

        static vector<designer_property_definition_t> get_layout_list()
        {
            auto result = get_control_base_list();
            {
                auto property = make_property<control>(U"rect", designer_value_type_t::rectangle, designer_editor_type_t::structure, &control::get_rect, &control::set_rect, designer_property_role_t::geometry);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_control_list()
        {
            auto result = get_layout_list();
            result.push_back(make_property<control>(U"tooltip_text", designer_value_type_t::text, designer_editor_type_t::text, &control::get_tooltip_text, &control::set_tooltip_text));
            {
                auto property = make_property<control>(U"background_color", designer_value_type_t::rgba, designer_editor_type_t::color, &control::get_background_color, &control::set_background_color);
                result.push_back(move(property));
            }
            {
                auto property = make_property<control>(U"visible", designer_value_type_t::boolean, designer_editor_type_t::boolean, &control::get_visible, &control::set_visible, designer_property_role_t::visibility);
                property.menu_editor = true;

                property.setter = [](control &item, const design_property_value_t &value)
                {
                    item.control::set_visible(get<bool>(value));
                };

                result.push_back(move(property));
            }
            {
                auto property = make_property<control>(U"enabled", designer_value_type_t::boolean, designer_editor_type_t::boolean, &control::get_enabled, &control::set_enabled, designer_property_role_t::availability);
                property.menu_editor = true;
                result.push_back(move(property));
            }
            {
                auto property = make_property<control>(U"tab_index", designer_value_type_t::uint64, designer_editor_type_t::number, &control::get_tab_index, &control::set_tab_index);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_container_control_list()
        {
            return get_control_list();
        }

        static vector<designer_property_definition_t> get_text_control_list()
        {
            auto result = get_control_list();
            {
                auto property = make_property<text_control>(U"foreground_color", designer_value_type_t::rgba, designer_editor_type_t::color, &text_control::get_foreground_color, &text_control::set_foreground_color);
                result.push_back(move(property));
            }
            {
                auto property = make_property<text_control>(U"font", designer_value_type_t::font, designer_editor_type_t::font, &text_control::get_font, &text_control::set_font);
                result.push_back(move(property));
            }

            return result;
        }

        template <typename control_type>
        static void append_text_alignment(vector<designer_property_definition_t> &result)
        {
            result.push_back(make_enum_property(U"horizontal_alignment", "horizontal_alignment", &control_type::get_horizontal_alignment, &control_type::set_horizontal_alignment, {{horizontal_alignment_t::left, U"left"}, {horizontal_alignment_t::center, U"center"}, {horizontal_alignment_t::right, U"right"}}));
            result.push_back(make_enum_property(U"vertical_alignment", "vertical_alignment", &control_type::get_vertical_alignment, &control_type::set_vertical_alignment, {{vertical_alignment_t::top, U"top"}, {vertical_alignment_t::center, U"center"}, {vertical_alignment_t::bottom, U"bottom"}}));
        }

        static vector<designer_property_definition_t> get_label_list()
        {
            auto result = get_text_control_list();
            {
                auto property = make_property<label>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &label::get_text, &label::set_text);
                result.push_back(move(property));
            }

            result.push_back(make_property<label>(U"multiline", designer_value_type_t::boolean, designer_editor_type_t::boolean, &label::get_multiline, &label::set_multiline));
            append_text_alignment<label>(result);
            return result;
        }

        static vector<designer_property_definition_t> get_rich_label_list()
        {
            auto result = get_text_control_list();
            auto property = make_property<rich_label>(U"rich_text_list", designer_value_type_t::collection, designer_editor_type_t::collection, &rich_label::get_rich_text_list, &rich_label::set_rich_text_list);
            property.action = U"edit_rich_text_list";
            result.push_back(move(property));
            result.push_back(make_property<rich_label>(U"multiline", designer_value_type_t::boolean, designer_editor_type_t::boolean, &rich_label::get_multiline, &rich_label::set_multiline));
            append_text_alignment<rich_label>(result);
            return result;
        }

        static vector<designer_property_definition_t> get_button_list()
        {
            auto result = get_text_control_list();
            {
                auto property = make_property<button>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &button::get_text, &button::set_text);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_textbox_list()
        {
            auto result = get_text_control_list();
            {
                auto property = make_property<textbox>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &textbox::get_text, &textbox::set_text);
                result.push_back(move(property));
            }
            {
                auto property = make_property<textbox>(U"read_only", designer_value_type_t::boolean, designer_editor_type_t::boolean, &textbox::get_read_only, &textbox::set_read_only);
                result.push_back(move(property));
            }
            {
                auto property = make_property<textbox>(U"selectable", designer_value_type_t::boolean, designer_editor_type_t::boolean, &textbox::get_selectable, &textbox::set_selectable);
                result.push_back(move(property));
            }
            {
                auto property = make_property<textbox>(U"multiline", designer_value_type_t::boolean, designer_editor_type_t::boolean, &textbox::get_multiline, &textbox::set_multiline);
                result.push_back(move(property));
            }
            {
                auto property = make_property<textbox>(U"max_length", designer_value_type_t::uint64, designer_editor_type_t::number, &textbox::get_max_length, &textbox::set_max_length);
                result.push_back(move(property));
            }
            {
                auto property = make_property<textbox>(U"horizontal_scrollbar_visible", designer_value_type_t::boolean, designer_editor_type_t::boolean, &textbox::get_horizontal_scrollbar_visible, &textbox::set_horizontal_scrollbar_visible);
                result.push_back(move(property));
            }
            {
                auto property = make_property<textbox>(U"vertical_scrollbar_visible", designer_value_type_t::boolean, designer_editor_type_t::boolean, &textbox::get_vertical_scrollbar_visible, &textbox::set_vertical_scrollbar_visible);
                result.push_back(move(property));
            }

            append_text_alignment<textbox>(result);
            return result;
        }

        static vector<designer_property_definition_t> get_selection_control_list()
        {
            return get_text_control_list();
        }

        static vector<designer_property_definition_t> get_item_control_list()
        {
            auto result = get_selection_control_list();
            {
                auto property = make_property<item_control>(U"item_list", designer_value_type_t::text_list, designer_editor_type_t::collection, [](const item_control &item) -> const vector<u32string> &
                {
                    return item.get_item_list().get_item_list();
                },

                [](item_control &item, const vector<u32string> &value)
                {
                    item.get_item_list().assign(value);
                });

                property.action = U"edit_collection";
                result.push_back(move(property));
            }
            {
                auto property = make_property<item_control>(U"selected_index", designer_value_type_t::int64, designer_editor_type_t::number, &item_control::get_selected_index, &item_control::set_selected_index, designer_property_role_t::selection);
                result.push_back(move(property));
            }
            {
                auto property = make_property<item_control>(U"selected_item", designer_value_type_t::text, designer_editor_type_t::text, &item_control::get_selected_item, nullptr);
                result.push_back(move(property));
            }
            {
                auto property = make_property<item_control>(U"row_height", designer_value_type_t::uint64, designer_editor_type_t::number, &item_control::get_row_height, &item_control::set_row_height);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_datetime_selector_list()
        {
            auto result = get_control_list();
            result.push_back(make_property<datetime_selector>(U"datetime", designer_value_type_t::datetime, designer_editor_type_t::datetime, &datetime_selector::get_datetime, &datetime_selector::set_datetime));
            return result;
        }

        static vector<designer_property_definition_t> get_combobox_list()
        {
            auto result = get_item_control_list();
            {
                auto property = make_enum_property(U"dropdown_style", "combobox_dropdown_style", &combobox::get_dropdown_style, &combobox::set_dropdown_style, {{combobox_dropdown_style_t::dropdown, U"dropdown"}, {combobox_dropdown_style_t::dropdown_list, U"dropdown_list"}});
                result.push_back(move(property));
            }
            {
                auto property = make_property<combobox>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &combobox::get_text, &combobox::set_text);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_listbox_list()
        {
            auto result = get_item_control_list();
            {
                auto property = make_property<listbox>(U"clear_selection_on_blank_click", designer_value_type_t::boolean, designer_editor_type_t::boolean, &listbox::get_clear_selection_on_blank_click, &listbox::set_clear_selection_on_blank_click);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_grid_list()
        {
            auto result = get_selection_control_list();
            {
                auto property = make_property<grid>(U"row_height", designer_value_type_t::uint64, designer_editor_type_t::number, &grid::get_row_height, &grid::set_row_height);
                result.push_back(move(property));
            }
            {
                auto property = make_property<grid>(U"header_height", designer_value_type_t::uint64, designer_editor_type_t::number, &grid::get_header_height, &grid::set_header_height);
                result.push_back(move(property));
            }
            {
                auto property = make_property<grid>(U"read_only", designer_value_type_t::boolean, designer_editor_type_t::boolean, &grid::get_read_only, &grid::set_read_only);
                result.push_back(move(property));
            }
            {
                auto property = make_property<grid>(U"selection_mode", designer_value_type_t::grid_selection_mode, designer_editor_type_t::choice, &grid::get_selection_mode, &grid::set_selection_mode);
                property.choice_list[""] = {u32string(U"cell"), u32string(U"row")};
                result.push_back(move(property));
            }
            {
                auto property = make_property<grid>(U"multi_select", designer_value_type_t::boolean, designer_editor_type_t::boolean, &grid::get_multi_select, &grid::set_multi_select);
                result.push_back(move(property));
            }
            {
                auto property = make_property<grid>(U"selected_index", designer_value_type_t::int64, designer_editor_type_t::number, &grid::get_selected_index, &grid::set_selected_index, designer_property_role_t::selection);
                property.phase = designer_apply_phase_t::after_children;
                result.push_back(move(property));
            }
            {
                auto property = make_property<grid>(U"clear_selection_on_blank_click", designer_value_type_t::boolean, designer_editor_type_t::boolean, &grid::get_clear_selection_on_blank_click, &grid::set_clear_selection_on_blank_click);
                result.push_back(move(property));
            }

            result.push_back(make_collection(U"column_list", U"edit_collection"));
            result.push_back(make_collection(U"row_list", U"edit_row_list"));
            return result;
        }

        static vector<designer_property_definition_t> get_listview_list()
        {
            auto result = get_selection_control_list();
            result.push_back(make_property<listview>(U"row_height", designer_value_type_t::uint64, designer_editor_type_t::number, &listview::get_row_height, &listview::set_row_height));
            result.push_back(make_property<listview>(U"header_height", designer_value_type_t::uint64, designer_editor_type_t::number, &listview::get_header_height, &listview::set_header_height));
            result.push_back(make_property<listview>(U"multi_select", designer_value_type_t::boolean, designer_editor_type_t::boolean, &listview::get_multi_select, &listview::set_multi_select));
            result.push_back(make_property<listview>(U"clear_selection_on_blank_click", designer_value_type_t::boolean, designer_editor_type_t::boolean, &listview::get_clear_selection_on_blank_click, &listview::set_clear_selection_on_blank_click));
            auto selection = make_property<listview>(U"selected_index", designer_value_type_t::int64, designer_editor_type_t::number, &listview::get_selected_index, &listview::set_selected_index, designer_property_role_t::selection);
            selection.phase = designer_apply_phase_t::after_children;
            result.push_back(move(selection));
            result.push_back(make_collection(U"column_list", U"edit_collection"));
            result.push_back(make_collection(U"item_list", U"edit_row_list"));
            return result;
        }

        static vector<designer_property_definition_t> get_checkbox_list()
        {
            auto result = get_text_control_list();
            {
                auto property = make_property<checkbox>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &checkbox::get_text, &checkbox::set_text);
                result.push_back(move(property));
            }
            {
                auto property = make_property<checkbox>(U"checked", designer_value_type_t::boolean, designer_editor_type_t::boolean, &checkbox::get_checked, &checkbox::set_checked);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_radiobutton_list()
        {
            auto result = get_text_control_list();
            {
                auto property = make_property<radiobutton>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &radiobutton::get_text, &radiobutton::set_text);
                result.push_back(move(property));
            }
            {
                auto property = make_property<radiobutton>(U"checked", designer_value_type_t::boolean, designer_editor_type_t::boolean, &radiobutton::get_checked, &radiobutton::set_checked);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_numericupdown_list()
        {
            auto result = get_text_control_list();
            {
                auto property = make_property<numericupdown>(U"minimum", designer_value_type_t::number, designer_editor_type_t::number, &numericupdown::get_minimum, &numericupdown::set_minimum);
                property.range_role = designer_range_role_t::minimum;
                result.push_back(move(property));
            }
            {
                auto property = make_property<numericupdown>(U"maximum", designer_value_type_t::number, designer_editor_type_t::number, &numericupdown::get_maximum, &numericupdown::set_maximum);
                property.range_role = designer_range_role_t::maximum;
                result.push_back(move(property));
            }
            {
                auto property = make_property<numericupdown>(U"value", designer_value_type_t::number, designer_editor_type_t::number, &numericupdown::get_value, &numericupdown::set_value);
                property.range_role = designer_range_role_t::value;
                result.push_back(move(property));
            }
            {
                auto property = make_property<numericupdown>(U"step", designer_value_type_t::number, designer_editor_type_t::number, &numericupdown::get_step, &numericupdown::set_step);
                result.push_back(move(property));
            }
            {
                auto property = make_property<numericupdown>(U"decimal_places", designer_value_type_t::uint32, designer_editor_type_t::number, &numericupdown::get_decimal_places, &numericupdown::set_decimal_places);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_slider_list()
        {
            auto result = get_control_list();
            {
                auto property = make_property<slider>(U"minimum", designer_value_type_t::int64, designer_editor_type_t::number, &slider::get_minimum, &slider::set_minimum);
                property.range_role = designer_range_role_t::minimum;
                result.push_back(move(property));
            }
            {
                auto property = make_property<slider>(U"maximum", designer_value_type_t::int64, designer_editor_type_t::number, &slider::get_maximum, &slider::set_maximum);
                property.range_role = designer_range_role_t::maximum;
                result.push_back(move(property));
            }
            {
                auto property = make_property<slider>(U"value", designer_value_type_t::int64, designer_editor_type_t::number, &slider::get_value, &slider::set_value);
                property.range_role = designer_range_role_t::value;
                result.push_back(move(property));
            }
            {
                auto property = make_enum_property(U"orientation", "orientation", &slider::get_orientation, &slider::set_orientation, {{orientation_t::horizontal, U"horizontal"}, {orientation_t::vertical, U"vertical"}});
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_progressbar_list()
        {
            auto result = get_control_list();
            {
                auto property = make_property<progressbar>(U"minimum", designer_value_type_t::int64, designer_editor_type_t::number, &progressbar::get_minimum, &progressbar::set_minimum);
                property.range_role = designer_range_role_t::minimum;
                result.push_back(move(property));
            }
            {
                auto property = make_property<progressbar>(U"maximum", designer_value_type_t::int64, designer_editor_type_t::number, &progressbar::get_maximum, &progressbar::set_maximum);
                property.range_role = designer_range_role_t::maximum;
                result.push_back(move(property));
            }
            {
                auto property = make_property<progressbar>(U"value", designer_value_type_t::int64, designer_editor_type_t::number, &progressbar::get_value, &progressbar::set_value);
                property.range_role = designer_range_role_t::value;
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_panel_list()
        {
            return get_container_control_list();
        }

        static vector<designer_property_definition_t> get_scrollpanel_list()
        {
            auto result = get_container_control_list();
            {
                auto property = make_property<scrollpanel>(U"horizontal_scrollbar_visible", designer_value_type_t::boolean, designer_editor_type_t::boolean, &scrollpanel::get_horizontal_scrollbar_visible, &scrollpanel::set_horizontal_scrollbar_visible);
                result.push_back(move(property));
            }
            {
                auto property = make_property<scrollpanel>(U"vertical_scrollbar_visible", designer_value_type_t::boolean, designer_editor_type_t::boolean, &scrollpanel::get_vertical_scrollbar_visible, &scrollpanel::set_vertical_scrollbar_visible);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_tabpage_list()
        {
            auto result = get_panel_list();
            result.push_back(make_property<tabpage>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &tabpage::get_text, &tabpage::set_text));
            return result;
        }

        static vector<designer_property_definition_t> get_tabcontrol_list()
        {
            auto result = get_container_control_list();
            {
                auto property = make_property<tabcontrol>(U"selected_index", designer_value_type_t::int64, designer_editor_type_t::number, &tabcontrol::get_selected_index, &tabcontrol::set_selected_index, designer_property_role_t::selection);
                property.phase = designer_apply_phase_t::after_children;
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"tab_position", designer_value_type_t::tab_position, designer_editor_type_t::choice, &tabcontrol::get_tab_position, &tabcontrol::set_tab_position);
                property.choice_list[""] = {u32string(U"top"), u32string(U"bottom"), u32string(U"left"), u32string(U"right")};
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"tab_size", designer_value_type_t::uint64, designer_editor_type_t::number, &tabcontrol::get_tab_size, &tabcontrol::set_tab_size);
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"page_close_button_visible", designer_value_type_t::boolean, designer_editor_type_t::boolean, &tabcontrol::get_page_close_button_visible, &tabcontrol::set_page_close_button_visible);
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"tab_font", designer_value_type_t::font, designer_editor_type_t::font, &tabcontrol::get_tab_font, &tabcontrol::set_tab_font);
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"tab_foreground_color", designer_value_type_t::rgba, designer_editor_type_t::color, &tabcontrol::get_tab_foreground_color, &tabcontrol::set_tab_foreground_color);
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"tab_background_color", designer_value_type_t::rgba, designer_editor_type_t::color, &tabcontrol::get_tab_background_color, &tabcontrol::set_tab_background_color);
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"selected_tab_foreground_color", designer_value_type_t::rgba, designer_editor_type_t::color, &tabcontrol::get_selected_tab_foreground_color, &tabcontrol::set_selected_tab_foreground_color);
                result.push_back(move(property));
            }
            {
                auto property = make_property<tabcontrol>(U"selected_tab_background_color", designer_value_type_t::rgba, designer_editor_type_t::color, &tabcontrol::get_selected_tab_background_color, &tabcontrol::set_selected_tab_background_color);
                result.push_back(move(property));
            }

            result.push_back(make_collection(U"page_list", U"edit_page_list"));
            return result;
        }

        static vector<designer_property_definition_t> get_treeview_list()
        {
            auto result = get_selection_control_list();
            {
                auto property = make_property<treeview>(U"clear_selection_on_blank_click", designer_value_type_t::boolean, designer_editor_type_t::boolean, &treeview::get_clear_selection_on_blank_click, &treeview::set_clear_selection_on_blank_click);
                result.push_back(move(property));
            }

            result.push_back(make_collection(U"node_list", U"edit_collection"));
            return result;
        }

        static vector<designer_property_definition_t> get_image_list()
        {
            auto result = get_control_list();
            {
                auto property = make_enum_property(U"stretch_mode", "image_stretch_mode", &image::get_stretch_mode, &image::set_stretch_mode, {{image_stretch_mode_t::fill, U"fill"}, {image_stretch_mode_t::contain, U"contain"}, {image_stretch_mode_t::cover, U"cover"}, {image_stretch_mode_t::none, U"none"}});
                result.push_back(move(property));
            }

            result.push_back(make_asset(true));
            return result;
        }

        static vector<designer_property_definition_t> get_screen_list()
        {
            auto result = get_control_list();
            {
                auto property = make_property<screen>(U"screen_id", designer_value_type_t::uint64, designer_editor_type_t::number, &screen::get_screen_id, &screen::set_screen_id);
                result.push_back(move(property));
            }

            result.push_back(make_property<screen>(U"accept_pointer", designer_value_type_t::boolean, designer_editor_type_t::boolean, &screen::get_accept_pointer, &screen::set_accept_pointer));
            result.push_back(make_property<screen>(U"accept_keyboard", designer_value_type_t::boolean, designer_editor_type_t::boolean, &screen::get_accept_keyboard, &screen::set_accept_keyboard));
            result.push_back(make_property<screen>(U"enable_virtual_keyboard", designer_value_type_t::boolean, designer_editor_type_t::boolean, &screen::get_enable_virtual_keyboard, &screen::set_enable_virtual_keyboard));
            result.push_back(make_property<screen>(U"enable_ime", designer_value_type_t::boolean, designer_editor_type_t::boolean, &screen::get_enable_ime, &screen::set_enable_ime));
            return result;
        }

        static vector<designer_property_definition_t> get_splitter_list()
        {
            auto result = get_container_control_list();
            {
                auto property = make_enum_property(U"orientation", "orientation", &splitter::get_orientation, &splitter::set_orientation, {{orientation_t::horizontal, U"horizontal"}, {orientation_t::vertical, U"vertical"}});
                result.push_back(move(property));
            }
            {
                auto property = make_property<splitter>(U"split_position", designer_value_type_t::number, designer_editor_type_t::number, &splitter::get_split_position, &splitter::set_split_position);
                result.push_back(move(property));
            }

            return result;
        }

        static vector<designer_property_definition_t> get_toolbar_list()
        {
            auto result = get_container_control_list();
            {
                auto property = make_property<toolbar>(U"tool_size", designer_value_type_t::uint64, designer_editor_type_t::number, &toolbar::get_tool_size, &toolbar::set_tool_size);
                result.push_back(move(property));
            }
            {
                auto property = make_property<toolbar>(U"spacing", designer_value_type_t::number, designer_editor_type_t::number, &toolbar::get_spacing, &toolbar::set_spacing);
                result.push_back(move(property));
            }

            result.push_back(make_collection(U"button_list", U"edit_toolbar"));
            return result;
        }

        static vector<designer_property_definition_t> get_menu_container_list()
        {
            return get_container_control_list();
        }

        static vector<designer_property_definition_t> get_menubar_list()
        {
            auto result = get_menu_container_list();
            {
                auto property = make_property<menubar>(U"font", designer_value_type_t::font, designer_editor_type_t::font, &menubar::get_font, &menubar::set_font);
                result.push_back(move(property));
            }
            {
                auto property = make_property<menubar>(U"row_height", designer_value_type_t::uint64, designer_editor_type_t::number, &menubar::get_row_height, &menubar::set_row_height);
                result.push_back(move(property));
            }

            result.push_back(make_collection(U"control_list", U"edit_menu"));
            return result;
        }

        static vector<designer_property_definition_t> get_menuitem_list()
        {
            auto result = get_menu_container_list();
            {
                auto property = make_property<menuitem>(U"text", designer_value_type_t::text, designer_editor_type_t::text, &menuitem::get_text, &menuitem::set_text, designer_property_role_t::text);
                result.push_back(move(property));
            }
            {
                auto property = make_property<menuitem>(U"shortcut", designer_value_type_t::text, designer_editor_type_t::collection, &menuitem::get_shortcut, &menuitem::set_shortcut, designer_property_role_t::shortcut);
                property.action = U"edit_menu";
                result.push_back(move(property));
            }
            {
                auto property = make_property<menuitem>(U"checkable", designer_value_type_t::boolean, designer_editor_type_t::boolean, &menuitem::get_checkable, &menuitem::set_checkable, designer_property_role_t::checkable);
                property.menu_editor = true;
                result.push_back(move(property));
            }
            {
                auto property = make_property<menuitem>(U"checked", designer_value_type_t::boolean, designer_editor_type_t::boolean, &menuitem::get_checked, &menuitem::set_checked, designer_property_role_t::checked);
                property.menu_editor = true;
                result.push_back(move(property));
            }
            {
                auto property = make_property<menuitem>(U"separator", designer_value_type_t::boolean, designer_editor_type_t::boolean, &menuitem::get_separator, &menuitem::set_separator, designer_property_role_t::separator);
                result.push_back(move(property));
            }

            result.push_back(make_asset(false));
            return result;
        }

        static vector<designer_property_definition_t> get_window_list()
        {
            auto result = get_container_control_list();
            {
                auto property = make_property<window>(U"title", designer_value_type_t::text, designer_editor_type_t::text, &window::get_title, &window::set_title);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"title_foreground_color", designer_value_type_t::rgba, designer_editor_type_t::color, &window::get_title_foreground_color, &window::set_title_foreground_color);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"title_background_color", designer_value_type_t::rgba, designer_editor_type_t::color, &window::get_title_background_color, &window::set_title_background_color);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"title_font", designer_value_type_t::font, designer_editor_type_t::font, &window::get_title_font, &window::set_title_font);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"physical_scale", designer_value_type_t::number, designer_editor_type_t::number, &window::get_physical_scale, &window::set_physical_scale, designer_property_role_t::physical_scale);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"curvature", designer_value_type_t::number, designer_editor_type_t::number, &window::get_curvature, &window::set_curvature);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"startup_position", designer_value_type_t::startup_position, designer_editor_type_t::choice, &window::get_startup_position, &window::set_startup_position);
                property.choice_list[""] = {u32string(U"none"), u32string(U"center")};
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"position", designer_value_type_t::vector3, designer_editor_type_t::structure, &window::get_position, &window::set_position);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"rotation", designer_value_type_t::vector3, designer_editor_type_t::structure, &window::get_rotation, &window::set_rotation);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"reference_object", designer_value_type_t::reference_object, designer_editor_type_t::choice, &window::get_reference_object, &window::set_reference_object);
                property.choice_list[""] = {u32string(U"world"), u32string(U"body"), u32string(U"head"), u32string(U"left"), u32string(U"right")};
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"show_title_bar", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_show_title_bar, &window::set_show_title_bar);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"show_border", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_show_border, &window::set_show_border);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"tracking_mode_set", designer_value_type_t::reference_set, designer_editor_type_t::multi_choice, &window::get_tracking_mode_set, &window::set_tracking_mode_set);
                property.multi_choice = true;
                property.choice_list[""] = {u32string(U"world"), u32string(U"body"), u32string(U"head"), u32string(U"left"), u32string(U"right")};
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"show_close_button", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_show_close_button, &window::set_show_close_button);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"movable", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_movable, &window::set_movable);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"rotatable", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_rotatable, &window::set_rotatable);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"resizable", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_resizable, &window::set_resizable);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"scalable", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_scalable, &window::set_scalable);
                result.push_back(move(property));
            }
            {
                auto property = make_property<window>(U"curvature_adjustable", designer_value_type_t::boolean, designer_editor_type_t::boolean, &window::get_curvature_adjustable, &window::set_curvature_adjustable);
                result.push_back(move(property));
            }

            result.front().read_only = true;
            result.push_back(make_asset(false));
            return result;
        }

        static const designer_property_definition_t *get_range_definition(const vector<designer_property_definition_t> &definition_list, designer_range_role_t role)
        {
            auto found = ranges::find(definition_list, role, &designer_property_definition_t::range_role);
            return (found == definition_list.end()) ? nullptr : &(*found);
        }

        static bool is_value_less(const design_property_value_t &left, const design_property_value_t &right)
        {
            return visit([&right](const auto &value)
            {
                using value_type = remove_cvref_t<decltype(value)>;

                if constexpr(is_arithmetic_v<value_type> && !is_same_v<value_type, bool>)
                {
                    return value < get<value_type>(right);
                }

                return false;
            },
            left);
        }

        static bool get_is_range_valid(const control &item, const design_property_map &value, const vector<designer_property_definition_t> &definition_list)
        {
            auto minimum_definition = get_range_definition(definition_list, designer_range_role_t::minimum);
            auto maximum_definition = get_range_definition(definition_list, designer_range_role_t::maximum);

            if(!minimum_definition || !maximum_definition)
            {
                return true;
            }

            auto minimum = value.contains(minimum_definition->name) ? value.get_value(minimum_definition->name) : minimum_definition->getter(item);
            auto maximum = value.contains(maximum_definition->name) ? value.get_value(maximum_definition->name) : maximum_definition->getter(item);
            return is_value_less(minimum, maximum);
        }

        static void apply_range(control &item, const design_property_map &value, const vector<designer_property_definition_t> &definition_list)
        {
            auto minimum_definition = get_range_definition(definition_list, designer_range_role_t::minimum);
            auto maximum_definition = get_range_definition(definition_list, designer_range_role_t::maximum);

            if(!minimum_definition || !maximum_definition)
            {
                return;
            }

            auto minimum = value.contains(minimum_definition->name) ? value.get_value(minimum_definition->name) : minimum_definition->getter(item);
            bool maximum_first = !is_value_less(minimum, maximum_definition->getter(item));
            auto first = maximum_first ? maximum_definition : minimum_definition;
            auto second = maximum_first ? minimum_definition : maximum_definition;

            for(const auto *definition : {first, second})
            {
                if(value.contains(definition->name))
                {
                    definition->setter(item, value.get_value(definition->name));
                }
            }
        }

        static void apply_range_value(control &item, const design_property_map &value, const vector<designer_property_definition_t> &definition_list)
        {
            auto definition = get_range_definition(definition_list, designer_range_role_t::value);

            if(definition && value.contains(definition->name))
            {
                definition->setter(item, value.get_value(definition->name));
            }
        }
};

designer_control_registry::designer_control_registry()
{
    register_control(U"label", [](const u32string &name)
    {
        return make_shared<label>(name);
    },

    definition_builder::get_label_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::label, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"textbox", [](const u32string &name)
    {
        return make_shared<textbox>(name);
    },

    definition_builder::get_textbox_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::textbox, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"datetime_selector", [](const u32string &name)
    {
        return make_shared<datetime_selector>(name);
    },

    definition_builder::get_datetime_selector_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::datetime_selector, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"combobox", [](const u32string &name)
    {
        return make_shared<combobox>(name);
    },

    definition_builder::get_combobox_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::combobox, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::item,
    false, {}});

    register_control(U"button", [](const u32string &name)
    {
        return make_shared<button>(name);
    },

    definition_builder::get_button_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::button, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"checkbox", [](const u32string &name)
    {
        return make_shared<checkbox>(name);
    },

    definition_builder::get_checkbox_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::checkbox, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"radiobutton", [](const u32string &name)
    {
        return make_shared<radiobutton>(name);
    },

    definition_builder::get_radiobutton_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::radiobutton, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"numericupdown", [](const u32string &name)
    {
        return make_shared<numericupdown>(name);
    },

    definition_builder::get_numericupdown_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::numericupdown, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"slider", [](const u32string &name)
    {
        return make_shared<slider>(name);
    },

    definition_builder::get_slider_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::slider, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"progressbar", [](const u32string &name)
    {
        return make_shared<progressbar>(name);
    },

    definition_builder::get_progressbar_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::progressbar, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"listbox", [](const u32string &name)
    {
        return make_shared<listbox>(name);
    },

    definition_builder::get_listbox_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::listbox, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::item,
    false, {}});

    register_control(U"listview", [](const u32string &name)
    {
        return make_shared<listview>(name);
    },

    definition_builder::get_listview_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::listview, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::table,
    true, {}});

    register_control(U"treeview", [](const u32string &name)
    {
        return make_shared<treeview>(name);
    },

    definition_builder::get_treeview_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::treeview, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::tree,
    false, {}});

    register_control(U"grid", [](const u32string &name)
    {
        return make_shared<grid>(name);
    },

    definition_builder::get_grid_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::grid, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::table,
    false, {}});

    register_control(U"panel", [](const u32string &name)
    {
        return make_shared<panel>(name);
    },

    definition_builder::get_panel_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::panel, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"scrollpanel", [](const u32string &name)
    {
        return make_shared<scrollpanel>(name);
    },

    definition_builder::get_scrollpanel_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::scrollpanel, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"tabcontrol", [](const u32string &name)
    {
        return make_shared<tabcontrol>(name);
    },

    definition_builder::get_tabcontrol_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::tabcontrol, rectangle);
    },
    designer_node_type_t::page_container,
    designer_content_type_t::none,
    false,
    U"tabpage",
    U"page_list",
    U"page",

    [](container_control &owner, shared_ptr<control> item, const u32string &)
    {
        dynamic_cast<tabcontrol &>(owner).get_page_list().add(move(item));
    },
    [](const container_control &owner) -> control *
    {
        return dynamic_cast<const tabcontrol &>(owner).get_selected_page();
    }});

    register_control(U"splitter", [](const u32string &name)
    {
        return make_shared<splitter>(name);
    },

    definition_builder::get_splitter_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::splitter, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"image", [](const u32string &name)
    {
        return make_shared<image>(name);
    },

    definition_builder::get_image_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::image, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"screen", [](const u32string &name)
    {
        return make_shared<screen>(name);
    },

    definition_builder::get_screen_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::screen, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"toolbar", [](const u32string &name)
    {
        return make_shared<toolbar>(name);
    },

    definition_builder::get_toolbar_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::toolbar, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::toolbar,
    false, {}});

    register_control(U"window", [](const u32string &name)
    {
        return make_shared<window>(name);
    },

    definition_builder::get_window_list(), designer_control_registration_t{false, [](const u32string &name)
    {
        return make_shared<designer_preview_window>(name);
    },

    [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::frame, rectangle);
    },
    designer_node_type_t::surface,
    designer_content_type_t::none,
    false, {}});

    register_control(U"tabpage", [](const u32string &name)
    {
        return make_shared<tabpage>(name);
    },

    definition_builder::get_tabpage_list(), designer_control_registration_t{false, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::frame, rectangle);
    },
    designer_node_type_t::page,
    designer_content_type_t::none,
    false, {}});

    register_control(U"menubar", [](const u32string &name)
    {
        return make_shared<menubar>(name);
    },

    definition_builder::get_menubar_list(), designer_control_registration_t{false, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::frame, rectangle);
    },
    designer_node_type_t::menu,
    designer_content_type_t::none,
    false,
    U"menuitem"});

    register_control(U"menuitem", [](const u32string &name)
    {
        return make_shared<menuitem>(name);
    },

    definition_builder::get_menuitem_list(), designer_control_registration_t{false, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::frame, rectangle);
    },
    designer_node_type_t::menu,
    designer_content_type_t::none,
    false, {}});

    register_control(U"rich_label", [](const u32string &name)
    {
        return make_shared<rich_label>(name);
    },

    definition_builder::get_rich_label_list(), designer_control_registration_t{true, {}, [](render_context &context, const render_rectangle_t &rectangle)
    {
        designer_toolbox_icon::render_control(context, designer_toolbox_icon::symbol_t::label, rectangle);
    },
    designer_node_type_t::control,
    designer_content_type_t::none,
    false, {}});

    register_control(U"blank", [](const u32string &name)
    {
        return make_shared<blank>(name);
    },

    definition_builder::get_layout_list(), designer_control_registration_t{true, [](const u32string &name)
    {
        return make_shared<designer_blank_preview>(name);
    },
    &designer_blank_preview::render_placeholder});
}

void designer_control_registry::register_control(const u32string &type, function<shared_ptr<control>(const u32string &)> factory, vector<designer_property_definition_t> definition_list, designer_control_registration_t registration)
{
    if(registration.collection_name.empty())
    {
        registration.collection_name = U"control_list";
        registration.reference_name = U"control";
    }

    if(!factory)
    {
        throw designer_error(U"designer_type", "factory is callable");
    }

    if(definition_list.empty())
    {
        definition_list = definition_builder::get_control_list();
    }

    set<u32string> name_set;

    for(const auto &definition : definition_list)
    {
        if((definition.name.empty() || !name_set.insert(definition.name).second) || !definition.getter)
        {
            throw designer_error(U"designer_property", "property definition has a unique name and direct getter");
        }
    }

    ranges::sort(definition_list.begin() + static_cast<ptrdiff_t>(1u), definition_list.end(), {}, &designer_property_definition_t::name);

    if(!entry_map.contains(type))
    {
        type_list.push_back(type);
    }

    entry_map.insert_or_assign(type, entry_t{move(factory), move(definition_list), move(registration)});
    default_property_cache.erase(type);
}

bool designer_control_registry::contains(const u32string &type) const
{
    return entry_map.contains(type);
}

const vector<u32string> &designer_control_registry::get_type_list() const
{
    return type_list;
}

vector<u32string> designer_control_registry::get_toolbox_type_list() const
{
    vector<u32string> result;

    for(const auto &type : type_list)
    {
        if(entry_map.at(type).registration.toolbox_visible)
        {
            result.push_back(type);
        }
    }

    return result;
}

const u32string &designer_control_registry::get_type_name(designer_node_type_t node_type) const
{
    auto found = ranges::find_if(type_list, [this, node_type](const u32string &type)
    {
        return entry_map.at(type).registration.node_type == node_type;
    });

    if(found == type_list.end())
    {
        throw designer_error(U"designer_type", "a control with the requested node role is registered");
    }

    return *found;
}

const designer_control_registration_t &designer_control_registry::get_registration(const u32string &type) const
{
    auto found = entry_map.find(type);

    if(found == entry_map.end())
    {
        throw designer_error(U"designer_type", "control type has registration metadata");
    }

    return found->second.registration;
}

shared_ptr<control> designer_control_registry::create_control(const u32string &type, const u32string &name, bool design_mode) const
{
    auto found = entry_map.find(type);

    if(found == entry_map.end())
    {
        throw designer_error(U"designer_type", "control type has an explicit Designer factory");
    }

    const auto &factory = (design_mode && found->second.registration.preview_factory) ? found->second.registration.preview_factory : found->second.factory;
    auto item = factory(name);

    if(!item || (item->get_name() != name))
    {
        throw designer_error(U"designer_type", "factory returns the requested control and name");
    }

    return item;
}

const vector<designer_property_definition_t> &designer_control_registry::get_property_definition_list(const u32string &type) const
{
    auto found = entry_map.find(type);

    if(found == entry_map.end())
    {
        throw designer_error(U"designer_type", "control type has explicit Designer property definitions");
    }

    return found->second.definition_list;
}

const u32string &designer_control_registry::get_property_name(const u32string &type, designer_property_role_t role) const
{
    const auto &definition_list = get_property_definition_list(type);
    auto found = ranges::find(definition_list, role, &designer_property_definition_t::role);

    if((role == designer_property_role_t::none) || (found == definition_list.end()))
    {
        throw designer_error(U"designer_property", "control has a property with the requested role");
    }

    return found->name;
}

design_property_map designer_control_registry::get_property_map(const control &item) const
{
    design_property_map result;

    for(const auto &definition : get_property_definition_list(item.get_type()))
    {
        if(definition.persisted && !definition.read_only)
        {
            result.insert(definition.name, definition.getter(item));
        }
    }

    return result;
}

const design_property_map &designer_control_registry::get_default_property_map(const u32string &type) const
{
    auto found = default_property_cache.find(type);

    if(found == default_property_cache.end())
    {
        auto prototype = create_control(type, U"designer_default", true);
        found = default_property_cache.emplace(type, get_property_map(*prototype)).first;
    }

    return found->second;
}

u32string designer_control_registry::get_property_validation_error(const control &item, const design_property_map &value) const
{
    const auto &definition_list = get_property_definition_list(item.get_type());

    for(const auto &[name, property] : value.get_item_list())
    {
        auto found = ranges::find(definition_list, name, &designer_property_definition_t::name);

        if((found == definition_list.end()) || (found->read_only || !found->setter))
        {
            return U"designer_property";
        }

        if(property.index() != found->value_index)
        {
            return U"designer_property_type";
        }

        if(auto number = get_if<double>(&property); number && !isfinite(*number))
        {
            return U"designer_number";
        }

        if(auto rectangle = get_if<rectangle_t>(&property); rectangle && ((rectangle->width == 0u) || (rectangle->height == 0u)))
        {
            return U"designer_dimensions";
        }

        if(auto face = get_if<font_t>(&property); face && ((face->family.empty() || (face->family.find(U'\0') != u32string::npos)) || (face->size == 0u)))
        {
            return U"designer_font_value";
        }

        if(auto date = get_if<optional<datetime_t>>(&property); (date && *date) && !(*date)->is_valid())
        {
            return U"designer_datetime_value";
        }

        if(auto run_list = get_if<vector<rich_text_t>>(&property))
        {
            for(const auto &run : *run_list)
            {
                const auto &face = run.font;

                if(face.family && (face.family->empty() || (face.family->find(U'\0') != u32string::npos)))
                {
                    return U"designer_font_value";
                }

                if(face.size && ((*face.size) == 0u))
                {
                    return U"rich_text_size_invalid";
                }
            }
        }
    }

    if(!definition_builder::get_is_range_valid(item, value, definition_list))
    {
        return U"designer_range";
    }

    auto range_value = definition_builder::get_range_definition(definition_list, designer_range_role_t::value);

    if(range_value && value.contains(range_value->name))
    {
        auto minimum = definition_builder::get_range_definition(definition_list, designer_range_role_t::minimum);
        auto maximum = definition_builder::get_range_definition(definition_list, designer_range_role_t::maximum);
        auto number = value.get_value(range_value->name);

        if((minimum && definition_builder::is_value_less(number, minimum->getter(item))) || (maximum && definition_builder::is_value_less(maximum->getter(item), number)))
        {
            return U"designer_range";
        }
    }

    if(auto surface = dynamic_cast<const window *>(&item))
    {
        double scale = value.contains(U"physical_scale") ? value.get_property<double>(U"physical_scale") : surface->get_physical_scale();
        double curvature = value.contains(U"curvature") ? value.get_property<double>(U"curvature") : surface->get_curvature();
        auto rectangle = value.contains(U"rect") ? value.get_property<rectangle_t>(U"rect") : surface->get_rect();
        bool rotatable = value.contains(U"rotatable") ? value.get_property<bool>(U"rotatable") : surface->get_rotatable();
        bool resizable = value.contains(U"resizable") ? value.get_property<bool>(U"resizable") : surface->get_resizable();
        bool title = value.contains(U"show_title_bar") ? value.get_property<bool>(U"show_title_bar") : surface->get_show_title_bar();
        constexpr double CONTROL_FRAME_EXTENT = 40.0;
        double frame = ((rotatable || resizable) && !surface->get_auxiliary()) ? CONTROL_FRAME_EXTENT : 0.0;
        auto menu = surface->get_menu();
        double menu_height = (menu && menu->get_visible()) ? static_cast<double>(menu->get_row_height()) : 0.0;
        double chrome_height = (frame + (title ? render_style::WINDOW_TITLE_HEIGHT : 0.0)) + menu_height;
        double width = ((static_cast<double>(rectangle.width) + frame) / render_style::LOGICAL_PIXELS_PER_METER) * scale;
        double height = ((static_cast<double>(rectangle.height) + chrome_height) / render_style::LOGICAL_PIXELS_PER_METER) * scale;

        if((scale <= 0.0) || ((!isfinite(width) || !isfinite(height)) || ((width <= 0.0) || (height <= 0.0))))
        {
            return U"designer_scale";
        }

        if((curvature < 0.0) || ((curvature * width) >= (2.0 * numbers::pi_v<double>)))
        {
            return U"designer_curvature";
        }
    }

    return {};
}

void designer_control_registry::apply_property_map(control &item, const design_property_map &value, const filesystem::path &, designer_apply_phase_t phase) const
{
    const auto &definition_list = get_property_definition_list(item.get_type());
    unordered_map<u32string, shared_ptr<const drawing_image>> asset_map;

    for(const auto &[name, property] : value.get_item_list())
    {
        auto found = ranges::find(definition_list, name, &designer_property_definition_t::name);

        if((((found == definition_list.end()) || !found->persisted) || found->read_only) || !found->setter)
        {
            throw designer_error(U"designer_property", "property is explicitly registered and writable");
        }

        if(property.index() != found->value_index)
        {
            throw designer_error(U"designer_property_type", "property has its declared Designer value type");
        }

        if(holds_alternative<double>(property) && !isfinite(get<double>(property)))
        {
            throw designer_error(U"designer_property_type", "numeric property is finite");
        }

        if((found->type == designer_value_type_t::image) || (found->type == designer_value_type_t::icon))
        {
            const auto &text = get<u32string>(property);
            shared_ptr<const drawing_image> decoded;

            if(!text.empty())
            {
                auto data = form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(text));
                decoded = (found->type == designer_value_type_t::image) ? drawing_image::load_memory(data) : drawing_image::load_ico(data);
            }

            asset_map.emplace(name, move(decoded));
        }
    }

    if(!definition_builder::get_is_range_valid(item, value, definition_list))
    {
        throw designer_error(U"designer_range", "minimum < maximum");
    }

    if(phase != designer_apply_phase_t::after_children)
    {
        definition_builder::apply_range(item, value, definition_list);
    }

    auto surface = dynamic_cast<window *>(&item);
    optional<double> curvature;

    if(surface && (phase != designer_apply_phase_t::after_children))
    {
        curvature = value.contains(U"curvature") ? value.get_property<double>(U"curvature") : surface->get_curvature();

        for(const auto &definition : definition_list)
        {
            const auto &name = definition.name;
            bool geometry = ((name == U"rect") || (name == U"physical_scale")) || ((name == U"rotatable") || (name == U"resizable"));

            if((geometry && value.contains(name)) && (value.get_value(name) != definition.getter(item)))
            {
                surface->set_curvature(0.0);
                break;
            }
        }
    }

    for(const auto &definition : definition_list)
    {
        if(curvature && (definition.name == U"curvature"))
        {
            continue;
        }

        if((!value.contains(definition.name) || (definition.range_role != designer_range_role_t::none)) || ((phase != designer_apply_phase_t::all) && (definition.phase != phase)))
        {
            continue;
        }

        if(auto asset = asset_map.find(definition.name); asset != asset_map.end())
        {
            if(definition.type == designer_value_type_t::image)
            {
                dynamic_cast<image &>(item).set_source(asset->second);
            }
            else if(surface)
            {
                surface->set_icon(asset->second);
            }
            else
            {
                dynamic_cast<menuitem &>(item).set_icon(asset->second);
            }
        }
        else
        {
            definition.setter(item, value.get_value(definition.name));
        }
    }

    if(phase != designer_apply_phase_t::after_children)
    {
        definition_builder::apply_range_value(item, value, definition_list);
    }

    if(curvature)
    {
        surface->set_curvature(*curvature);
    }
}

vector<designer_property_t> designer_control_registry::get_property_list(const control &item, bool runtime) const
{
    const auto &default_value = get_default_property_map(item.get_type());
    vector<designer_property_t> result;

    for(const auto &definition : get_property_definition_list(item.get_type()))
    {
        designer_property_t property;
        property.name = definition.name;

        if(runtime && (definition.role == designer_property_role_t::asset))
        {
            shared_ptr<const drawing_image> source;

            if(auto picture = dynamic_cast<const image *>(&item))
            {
                source = picture->get_source();
            }
            else if(auto surface = dynamic_cast<const window *>(&item))
            {
                source = surface->get_icon();
            }
            else if(auto menu = dynamic_cast<const menuitem *>(&item))
            {
                source = menu->get_icon();
            }

            property.value = source ? form_designer_support::convert_str_to_u32str((to_string(source->get_width()) + " × ") + to_string(source->get_height())) : u32string{};
            property.runtime_asset = move(source);
        }
        else if((runtime && (definition.editor == designer_editor_type_t::collection)) && (definition.action != U"edit_rich_text_list"))
        {
            property.value = definition_builder::get_runtime_collection_summary(item, definition.name);
            property.runtime_value = definition.getter(item);
        }
        else
        {
            property.value = definition.getter(item);
        }

        property.read_only = definition.read_only;
        property.choice_list = definition.choice_list;
        property.action = definition.action;
        property.multi_choice = definition.multi_choice;
        property.type = definition.type;
        property.editor = definition.editor;
        property.role = definition.role;

        if(default_value.contains(definition.name))
        {
            property.default_value = default_value.get_value(definition.name);
        }

        result.push_back(move(property));
    }

    if(runtime)
    {
        if(auto tree = dynamic_cast<const treeview *>(&item))
        {
            u32string path;

            for(auto node = tree->get_selected_node();node != nullptr;node = node->get_parent())
            {
                path = path.empty() ? node->get_text() : ((node->get_text() + U" / ") + path);
            }

            result.push_back(designer_property_t{U"selected_node", move(path), true});
        }
        else if(auto table = dynamic_cast<const grid *>(&item))
        {
            u32string text;

            for(const auto &cell : table->get_selected_cell_list())
            {
                if(!text.empty())
                {
                    text += U"; ";
                }

                text += form_designer_support::convert_str_to_u32str((to_string(cell.row) + ", ") + to_string(cell.column));
            }

            result.push_back(designer_property_t{U"selected_cell_list", move(text), true});
        }

        ranges::sort(result, {}, &designer_property_t::name);
    }

    return result;
}

void designer_control_registry::add_control(container_control &owner, shared_ptr<control> item, const u32string &text) const
{
    const auto &registration = get_registration(owner.get_type());

    if(registration.add_control)
    {
        registration.add_control(owner, move(item), text);
    }
    else
    {
        owner.get_control_list().add(move(item));
    }
}

control *designer_control_registry::get_selected_control(const container_control &owner) const
{
    const auto &registration = get_registration(owner.get_type());
    return registration.get_selected_control ? registration.get_selected_control(owner) : nullptr;
}