#include "container_control.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace easyvr
{
    using namespace std;

    container_control::container_control(const u32string &name, const u32string &type) : control(name, type), control_list(*this)
    {
    }

    control_collection &container_control::get_control_list()
    {
        return control_list;
    }

    const control_collection &container_control::get_control_list() const
    {
        return control_list;
    }

    vector<control *> container_control::get_child_list() const
    {
        return control_list.get_item_list();
    }

    vector<control *> container_control::get_active_child_list() const
    {
        return get_child_list();
    }

    bool container_control::contains_child(const control &child) const
    {
        return control_list.contains(child);
    }

    bool container_control::contains_child(const u32string &child_name) const
    {
        return control_list.contains(child_name);
    }

    size_t container_control::get_child_count() const
    {
        return control_list.get_size();
    }

    control &container_control::get_child(size_t index) const
    {
        return control_list.get_control(index);
    }

    control &container_control::get_child(const u32string &child_name) const
    {
        return control_list.get_control(child_name);
    }

    size_t container_control::get_child_index(const control &child) const
    {
        return control_list.get_index(child);
    }

    void container_control::insert_child(size_t index, control &child, const u32string &)
    {
        control_list.insert(index, child);
    }

    void container_control::insert_child(size_t index, std::shared_ptr<control> child, const u32string &)
    {
        control_list.insert(index, std::move(child));
    }

    shared_ptr<control> container_control::remove_child(control &child)
    {
        return control_list.remove(child);
    }

    void container_control::clear_child_list()
    {
        control_list.clear();
    }

    void container_control::set_child_text(control &, const u32string &)
    {
        auto change = get_change_guard();
        fail(error_key_t::child_text_unsupported);
    }

    const u32string &container_control::get_child_collection_name() const
    {
        static const u32string COLLECTION_NAME = U"children";
        return COLLECTION_NAME;
    }

    const u32string &container_control::get_child_reference_name() const
    {
        static const u32string REFERENCE_NAME = U"control";
        return REFERENCE_NAME;
    }

    optional<u32string> container_control::get_child_text(const control &) const
    {
        return {};
    }

    optional<u32string> container_control::get_selected_child_property_name() const
    {
        return {};
    }

    optional<int64_t> container_control::get_collection_selected_index() const
    {
        return {};
    }

    control *container_control::get_selected_child() const
    {
        return nullptr;
    }

    bool container_control::is_child_active(const control &child) const
    {
        return contains_child(child);
    }

    optional<rectangle_t> container_control::get_managed_child_rectangle(const control &, const rectangle_t &) const
    {
        return {};
    }

    optional<int64_t> container_control::get_selection_index_at(double, double, const rectangle_t &) const
    {
        return {};
    }

    void container_control::add(control &child)
    {
        insert_child(get_child_count(), child, U"");
    }

    void container_control::add(std::shared_ptr<control> child)
    {
        insert_child(get_child_count(), std::move(child), U"");
    }

    void container_control::insert(size_t index, control &child)
    {
        insert_child(index, child, U"");
    }

    void container_control::insert(size_t index, std::shared_ptr<control> child)
    {
        insert_child(index, std::move(child), U"");
    }

    void container_control::remove(control &child)
    {
        remove_child(child);
    }

    void container_control::clear()
    {
        clear_child_list();
    }
}