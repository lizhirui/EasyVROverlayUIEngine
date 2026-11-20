#include "listview_item.h"
#include "listview.h"
#include "listview_item_collection.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    void listview_item::notify_changed()
    {
        if(owner)
        {
            owner->owner.invalidate();
        }
    }

    listview_item::listview_item(vector<u32string> cell_list, shared_ptr<const drawing_image> icon, u32string tag) : cell_list(*this, move(cell_list)), icon(move(icon)), tag(move(tag))
    {
    }

    listview_cell_collection &listview_item::get_cell_list()
    {
        return cell_list;
    }

    const listview_cell_collection &listview_item::get_cell_list() const
    {
        return cell_list;
    }

    const shared_ptr<const drawing_image> &listview_item::get_icon() const
    {
        return icon;
    }

    void listview_item::set_icon(shared_ptr<const drawing_image> value)
    {
        if(icon != value)
        {
            icon = move(value);
            notify_changed();
        }
    }

    const u32string &listview_item::get_tag() const
    {
        return tag;
    }

    void listview_item::set_tag(const u32string &value)
    {
        tag = value;
    }
}