#include "toolbar_demo_page.h"
#include "drawing_image.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/label.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/window.h"
#include "easyvr/dialog/color_dialog.h"
#include "easyvr/control/toolbar.h"
#include "easyvr/control/tooltip.h"
#include <cstdint>
#include <memory>
#include <iomanip>
#include <sstream>
#include <vector>

using namespace std;
using namespace easyvr;

shared_ptr<const drawing_image> toolbar_demo_page::create_icon(const u32string &name)
{
    constexpr uint64_t EXTENT = 24u;
    constexpr size_t CHANNEL_COUNT = 4u;
    constexpr int64_t CENTER = 12;
    constexpr int64_t STROKE = 2;
    constexpr int64_t OUTER_RADIUS_SQUARED = 100;
    constexpr int64_t INNER_RADIUS_SQUARED = 49;
    vector<uint8_t> pixel_data(static_cast<size_t>(EXTENT * EXTENT) * CHANNEL_COUNT, uint8_t{0u});

    for(uint64_t y = 0u;y < EXTENT;y++)
    {
        for(uint64_t x = 0u;x < EXTENT;x++)
        {
            int64_t dx = static_cast<int64_t>(x) - CENTER;
            int64_t dy = static_cast<int64_t>(y) - CENTER;
            int64_t radius = (dx * dx) + (dy * dy);
            bool inside = ((x >= 3u) && (x <= 21u)) && ((y >= 3u) && (y <= 21u));
            bool painted = false;

            if(name == U"add")
            {
                painted = inside && (((dx >= -STROKE) && (dx <= STROKE)) || ((dy >= -STROKE) && (dy <= STROKE)));
            }
            else if(name == U"reset")
            {
                painted = (((radius >= INNER_RADIUS_SQUARED) && (radius <= OUTER_RADIUS_SQUARED)) && !((dx < 0) && (dy < 0))) || (((x >= 2u) && (x <= 9u)) && ((y >= 3u) && (y <= x)));
            }
            else if(name == U"color")
            {
                painted = radius <= OUTER_RADIUS_SQUARED;
            }
            else
            {
                painted = inside && ((((dx - dy) >= -STROKE) && ((dx - dy) <= STROKE)) || (((dx + dy) >= -STROKE) && ((dx + dy) <= STROKE)));
            }

            if(painted)
            {
                size_t offset = static_cast<size_t>((y * EXTENT) + x) * CHANNEL_COUNT;
                pixel_data[offset] = (name == U"color") ? static_cast<uint8_t>((x * 255u) / (EXTENT - 1u)) : uint8_t{120u};
                pixel_data[offset + 1u] = (name == U"color") ? static_cast<uint8_t>((y * 255u) / (EXTENT - 1u)) : uint8_t{210u};
                pixel_data[offset + 2u] = (name == U"color") ? uint8_t{128u} : uint8_t{255u};
                pixel_data[offset + 3u] = 255u;
            }
        }
    }

    return make_shared<drawing_image>(EXTENT, EXTENT, move(pixel_data));
}

void toolbar_demo_page::open_color_dialog(control_base &source)
{
    toolbar_demo_page *page = nullptr;
    window *owner = nullptr;

    for(auto *current = &source;current != nullptr;current = current->get_parent())
    {
        if(auto *item = dynamic_cast<toolbar_demo_page *>(current))
        {
            page = item;
        }

        if(auto *item = dynamic_cast<window *>(current))
        {
            owner = item;
        }
    }

    if((page == nullptr) || (owner == nullptr))
    {
        return;
    }

    if(page->dialog_color && !page->dialog_color->get_closed())
    {
        page->dialog_color->activate();
        return;
    }

    auto dialog = make_shared<color_dialog>(U"demo_color");
    dialog->set_color(INITIAL_COLOR);
    weak_ptr<color_dialog> dialog_reference = dialog;
    weak_ptr<control_base> status_reference = page->get_control_list()[U"toolbar_status"].shared_from_this();

    dialog->on_closed += [dialog_reference, status_reference](control_base &, event_data_t &)
    {
        auto selected = dialog_reference.lock();
        auto status = dynamic_pointer_cast<label>(status_reference.lock());

        if((selected && status) && selected->get_accepted())
        {
            ostringstream text;
            (((((text << "Color: 0x") << uppercase) << hex) << setw(8)) << setfill('0')) << selected->get_color();
            status->set_text(convert_str_to_u32str(text.str()));
            status->set_background_color(selected->get_color());
        }
    };

    page->dialog_color = dialog;
    dialog->show_dialog(*owner);
}

toolbar_demo_page::toolbar_demo_page(const u32string &name) : tabpage(name)
{
    auto bar = make_shared<toolbar>(U"toolbar_sample");
    bar->set_rect({12u, 12u, 560u, 40u});
    auto add = make_shared<toolbar_button>(U"tool_add");
    add->set_icon(create_icon(U"add"));
    add->set_tooltip_text(U"Add an item. The entire icon button responds to clicks or Enter.");
    bar->button_list.add(add);
    auto reset = make_shared<toolbar_button>(U"tool_reset");
    reset->set_icon(create_icon(U"reset"));
    reset->set_tooltip_text(U"Reset the item count to zero.");
    bar->button_list.add(reset);
    auto unavailable = make_shared<toolbar_button>(U"tool_unavailable");
    unavailable->set_icon(create_icon(U"remove"));
    unavailable->set_tooltip_text(U"This action is unavailable.");
    unavailable->set_enabled(false);
    bar->button_list.add(unavailable);
    auto separator = make_shared<toolbar_button>(U"separator_line");
    separator->set_separator(true);
    bar->button_list.add(separator);
    auto color = make_shared<toolbar_button>(U"tool_color");
    color->set_icon(create_icon(U"color"));
    color->set_tooltip_text(U"Choose an RGBA color with the standard color dialog.");

    color->on_click += [](control_base &source, event_data_t &)
    {
        open_color_dialog(source);
    };

    bar->button_list.add(color);
    get_control_list().add(bar);
    auto status = make_shared<label>(U"toolbar_status");
    status->set_rect({12u, 70u, 540u, 30u});
    status->set_text(U"Hover an icon for help; use Tab and Enter.");
    get_control_list().add(status);
    auto help = make_shared<tooltip>(U"tooltip_status");
    help->set_target(status.get());
    help->set_text(U"This ordinary label uses the standalone tooltip component. Tooltips wrap at the window edge without reducing the font size.");
    get_control_list().add(help);
    auto instruction = make_shared<label>(U"toolbar_instruction");
    instruction->set_rect({12u, 118u, 540u, 30u});
    instruction->set_text(U"Hover the status label for a standalone tooltip.");
    get_control_list().add(instruction);
    auto count = make_shared<uint64_t>(0u);
    weak_ptr<label> status_reference = status;

    add->on_click += [count, status_reference](control_base &, event_data_t &)
    {
        if(auto target = status_reference.lock())
        {
            (*count)++;
            target->set_text(U"Item count: " + convert_str_to_u32str(to_string(*count)));
        }
    };

    reset->on_click += [count, status_reference](control_base &, event_data_t &)
    {
        if(auto target = status_reference.lock())
        {
            *count = 0u;
            target->set_text(U"Item count: 0");
        }
    };
}