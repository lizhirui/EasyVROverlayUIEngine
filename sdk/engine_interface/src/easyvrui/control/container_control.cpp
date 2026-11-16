#include "container_control.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    container_control::container_control(const u32string &name, const u32string &type) : control(name, type)
    {
    }

    void container_control::validate_control(const control &) const
    {
    }

    void container_control::notify_control_added(control &item, size_t index)
    {
        event_data_t event{*this, {}};
        event.data.insert(U"control", item.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        on_control_added.call(*this, event);
    }

    void container_control::notify_control_removed(control &item, size_t index)
    {
        event_data_t event{*this, {}};
        event.data.insert(U"control", item.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        on_control_removed.call(*this, event);
    }

    void container_control::notify_control_list_cleared()
    {
    }

    control_collection &container_control::get_control_list()
    {
        if(!control_list)
        {
            control_list = make_unique<control_collection>(*this);
        }

        return *control_list;
    }

    const control_collection &container_control::get_control_list() const
    {
        return const_cast<container_control *>(this)->get_control_list();
    }

    vector<control *> container_control::get_active_control_list() const
    {
        return get_control_list().get_item_list();
    }

    bool container_control::is_control_active(const control &item) const
    {
        return get_control_list().contains(item);
    }

    optional<rectangle_t> container_control::get_managed_control_rectangle(const control &, const rectangle_t &) const
    {
        return {};
    }

    optional<int64_t> container_control::get_selection_index_at(double, double, const rectangle_t &) const
    {
        return {};
    }

    std::vector<control *> container_control::get_active_item_list() const
    {
        return get_active_control_list();
    }
}