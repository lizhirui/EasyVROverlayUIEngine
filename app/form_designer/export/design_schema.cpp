#include "design_schema.h"
#include "../designer_control_registry.h"
#include "easyvr/control/control.h"
#include "easyvr/control/panel.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/window.h"
#include "easyvr/control/label.h"
#include "easyvr/control/textbox.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/listbox.h"
#include "easyvr/control/listview.h"
#include "easyvr/control/button.h"
#include "easyvr/control/checkbox.h"
#include "easyvr/control/radiobutton.h"
#include "easyvr/control/numericupdown.h"
#include "easyvr/control/slider.h"
#include "easyvr/control/progressbar.h"
#include "easyvr/control/treeview.h"
#include "easyvr/control/scrollpanel.h"
#include "easyvr/control/image.h"
#include "easyvr/control/splitter.h"
#include "easyvr/control/screen.h"
#include "easyvr/control/grid.h"
#include "easyvr/control/menubar.h"
#include "easyvr/control/toolbar.h"
#include "easyvr/control/menuitem.h"
#include "easyvr/control/text_control.h"
#include "easyvr/control/item_control.h"
#include "../designer_error.h"
#include <type_traits>

using namespace std;

class design_schema::implementation
{
    private:
        friend class design_schema;

        template <typename native_type>
        static void append(map<u32string, design_property_t> &result)
        {
            native_type::visit_property_table([&](u32string_view name, auto getter, auto setter)
            {
                using value_type = remove_cvref_t<invoke_result_t<decltype(getter), const native_type &>>;
                static_cast<void>(getter);
                static_cast<void>(setter);
                constexpr bool READ_ONLY = is_same_v<decay_t<decltype(setter)>, nullptr_t>;

                if constexpr(easyvr::IS_OPTIONAL_TYPE<value_type>)
                {
                    result.insert_or_assign(u32string(name), design_property_t{easyvr::property_value(typename value_type::value_type{}).index(), true, READ_ONLY});
                }
                else
                {
                    result.insert_or_assign(u32string(name), design_property_t{easyvr::property_value(value_type{}).index(), false, READ_ONLY});
                }
            });
        }
};

map<u32string, design_property_t> design_schema::get_property_map(const u32string &type)
{
    map<u32string, design_property_t> result;
    implementation::append<easyvr::control_base>(result);
    implementation::append<easyvr::control>(result);

    if(((type == U"control") || (type == U"panel")) || (type == U"tabpage"))
    {
        return result;
    }

    if(type == U"tabcontrol")
    {
        implementation::append<easyvr::tabcontrol>(result);
        return result;
    }

    if(type == U"window")
    {
        implementation::append<easyvr::window>(result);
        return result;
    }

    if(type == U"label")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::label>(result);
        return result;
    }

    if(type == U"textbox")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::textbox>(result);
        return result;
    }

    if(type == U"combobox")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::item_control>(result);
        implementation::append<easyvr::combobox>(result);
        return result;
    }

    if(type == U"listbox")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::item_control>(result);
        return result;
    }

    if(type == U"listview")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::grid>(result);
        implementation::append<easyvr::listview>(result);
        return result;
    }

    if(type == U"button")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::button>(result);
        return result;
    }

    if(type == U"checkbox")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::checkbox>(result);
        return result;
    }

    if(type == U"radiobutton")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::radiobutton>(result);
        return result;
    }

    if(type == U"numericupdown")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::numericupdown>(result);
        return result;
    }

    if(type == U"slider")
    {
        implementation::append<easyvr::slider>(result);
        return result;
    }

    if(type == U"progressbar")
    {
        implementation::append<easyvr::progressbar>(result);
        return result;
    }

    if(type == U"treeview")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::treeview>(result);
        return result;
    }

    if(type == U"scrollpanel")
    {
        implementation::append<easyvr::scrollpanel>(result);
        return result;
    }

    if(type == U"image")
    {
        implementation::append<easyvr::image>(result);
        return result;
    }

    if(type == U"splitter")
    {
        implementation::append<easyvr::splitter>(result);
        return result;
    }

    if(type == U"screen")
    {
        implementation::append<easyvr::screen>(result);
        return result;
    }

    if(type == U"grid")
    {
        implementation::append<easyvr::text_control>(result);
        implementation::append<easyvr::grid>(result);
        return result;
    }

    if(type == U"toolbar")
    {
        implementation::append<easyvr::toolbar>(result);
        return result;
    }

    if(type == U"menubar")
    {
        implementation::append<easyvr::menubar>(result);
        return result;
    }

    if(type == U"menuitem")
    {
        implementation::append<easyvr::menuitem>(result);
        return result;
    }

    throw designer_error(U"designer_export_type", "native_type_is_constructible");
}

set<u32string> design_schema::get_event_set(const u32string &type)
{
    designer_control_registry registry;

    if(!registry.contains(type))
    {
        throw designer_error(U"designer_export_type", "registry.contains(type)");
    }

    auto event_list = registry.get_event_list(type);
    return set<u32string>(event_list.begin(), event_list.end());
}