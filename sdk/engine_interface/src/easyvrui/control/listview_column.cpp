#include "listview_column.h"
#include "common/require.h"
#include "listview.h"
#include "listview_column_collection.h"
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

namespace easyvrui
{
    using namespace std;

    listview_column::listview_column(u32string text, uint64_t width) : text(move(text)), width(width)
    {
        REQUIRE((width > 0u) && (width <= static_cast<uint64_t>(numeric_limits<int64_t>::max())), error_key_t::positive_rect_required);
    }

    const u32string &listview_column::get_text() const
    {
        return text;
    }

    void listview_column::set_text(const u32string &value)
    {
        if(text == value)
        {
            return;
        }

        text = value;

        if(owner)
        {
            owner->owner.notify_column_list_changed();
        }
    }

    uint64_t listview_column::get_width() const
    {
        return width;
    }

    void listview_column::set_width(uint64_t value)
    {
        if(value == width)
        {
            return;
        }

        REQUIRE((value > 0u) && (value <= static_cast<uint64_t>(numeric_limits<int64_t>::max())), error_key_t::positive_rect_required);

        if(owner)
        {
            owner->validate_width(*this, value);
        }

        width = value;

        if(owner)
        {
            owner->owner.notify_column_width_changed(*this);
        }
    }
}