#include "toolbar_demo_page.h"
#include <easyvrui.h>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>

using namespace std;
using namespace easyvrui;

void toolbar_demo_page::open_color_dialog()
{
    auto page = page_reference.lock();

    if(!page || page->get_disposed())
    {
        return;
    }

    shared_ptr<window> owner;

    for(auto current = page->get_parent();current != nullptr;current = current->get_parent())
    {
        if(auto item = dynamic_cast<window *>(current))
        {
            owner = dynamic_pointer_cast<window>(item->shared_from_this());
            break;
        }
    }

    if(!owner)
    {
        return;
    }

    auto status = dynamic_pointer_cast<label>(page->get_control_list()[U"label_toolbar_status"].shared_from_this());
    auto selected = color_dialog(INITIAL_COLOR, {}, owner.get());

    if((selected && !owner->get_closed()) && !status->get_disposed())
    {
        ostringstream text;
        (((((text << "Color: 0x") << uppercase) << hex) << setw(8)) << setfill('0')) << (*selected);
        status->set_text(convert_str_to_u32str(text.str()));
        status->set_background_color(*selected);
    }
}

toolbar_demo_page::toolbar_demo_page(const shared_ptr<tabpage> &page) : page_reference(page)
{
    REQUIRE(page != nullptr, error_key_t::property_type_mismatch);
    auto &bar = dynamic_cast<toolbar &>(page->get_control_list()[U"toolbar_sample"]);
    auto add = dynamic_pointer_cast<toolbar_button>(bar.button_list[U"toolbar_button_add"].shared_from_this());
    auto reset = dynamic_pointer_cast<toolbar_button>(bar.button_list[U"toolbar_button_reset"].shared_from_this());
    auto color = dynamic_pointer_cast<toolbar_button>(bar.button_list[U"toolbar_button_color"].shared_from_this());
    auto status = dynamic_pointer_cast<label>(page->get_control_list()[U"label_toolbar_status"].shared_from_this());
    auto &help = dynamic_cast<tooltip &>(page->get_control_list()[U"tooltip_status"]);
    help.set_target(status.get());
    weak_ptr<uint8_t> token = lifetime;

    uint64_t color_token = color->on_click.add([this, token](control_base &, event_data_t &)
    {
        if(!token.expired())
        {
            open_color_dialog();
        }
    });

    subscription_list.push_back({color, color_token});
    auto count = make_shared<uint64_t>(0u);
    weak_ptr<label> status_reference = status;

    uint64_t add_token = add->on_click.add([count, status_reference](control_base &, event_data_t &)
    {
        if(auto target = status_reference.lock(); target && !target->get_disposed())
        {
            (*count)++;
            target->set_text(U"Item count: " + convert_str_to_u32str(to_string(*count)));
        }
    });

    subscription_list.push_back({add, add_token});

    uint64_t reset_token = reset->on_click.add([count, status_reference](control_base &, event_data_t &)
    {
        if(auto target = status_reference.lock(); target && !target->get_disposed())
        {
            *count = 0u;
            target->set_text(U"Item count: 0");
        }
    });

    subscription_list.push_back({reset, reset_token});
}

toolbar_demo_page::~toolbar_demo_page()
{
    lifetime.reset();

    for(const auto &entry : subscription_list)
    {
        if(auto item = entry.item.lock())
        {
            item->on_click.remove(entry.token);
        }
    }
}