#include "toolbar_button_collection.h"
#include "easyvrui/common/require.h"
#include "toolbar.h"
#include "common/error.h"
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    toolbar_button_collection::toolbar_button_collection(toolbar &value) : owner(&value)
    {
    }

    toolbar_button_collection::~toolbar_button_collection() = default;

    size_t toolbar_button_collection::get_size() const
    {
        return owner->get_control_list().get_size();
    }

    bool toolbar_button_collection::is_empty() const
    {
        return owner->get_control_list().is_empty();
    }

    bool toolbar_button_collection::contains(const toolbar_button &item) const
    {
        return owner->get_control_list().contains(item);
    }

    bool toolbar_button_collection::contains(const u32string &name) const
    {
        return owner->get_control_list().contains(name);
    }

    toolbar_button &toolbar_button_collection::get_item(size_t index) const
    {
        return dynamic_cast<toolbar_button &>(owner->get_control_list().get_control(index));
    }

    toolbar_button &toolbar_button_collection::get_item(const u32string &name) const
    {
        return dynamic_cast<toolbar_button &>(owner->get_control_list().get_control(name));
    }

    size_t toolbar_button_collection::get_index(const toolbar_button &item) const
    {
        REQUIRE(contains(item), error_key_t::item_not_in_collection);
        return owner->get_control_list().get_index(item);
    }

    vector<toolbar_button *> toolbar_button_collection::get_item_list() const
    {
        vector<toolbar_button *> result;
        const auto &item_list = owner->get_control_list().get_item_list();
        result.reserve(item_list.size());

        for(auto item : item_list)
        {
            result.push_back(&dynamic_cast<toolbar_button &>(*item));
        }

        return result;
    }

    void toolbar_button_collection::insert(size_t index, shared_ptr<toolbar_button> item)
    {
        owner->get_control_list().insert(index, move(item));
    }

    toolbar_button &toolbar_button_collection::insert(size_t index, const u32string &name)
    {
        auto item = make_shared<toolbar_button>(name);
        auto expected_owner = owner;
        insert(index, item);
        REQUIRE(item->get_parent() == expected_owner, error_key_t::item_not_in_collection);
        return *item;
    }

    void toolbar_button_collection::add(shared_ptr<toolbar_button> item)
    {
        insert(get_size(), move(item));
    }

    toolbar_button &toolbar_button_collection::add(const u32string &name)
    {
        return insert(get_size(), name);
    }

    shared_ptr<toolbar_button> toolbar_button_collection::remove(size_t index)
    {
        return dynamic_pointer_cast<toolbar_button>(owner->get_control_list().remove(index));
    }

    shared_ptr<toolbar_button> toolbar_button_collection::remove(toolbar_button &item)
    {
        return remove(get_index(item));
    }

    shared_ptr<toolbar_button> toolbar_button_collection::remove(const u32string &name)
    {
        return remove(get_item(name));
    }

    void toolbar_button_collection::clear()
    {
        owner->get_control_list().clear();
    }

    toolbar_button &toolbar_button_collection::operator[](size_t index) const
    {
        return get_item(index);
    }

    toolbar_button &toolbar_button_collection::operator[](const u32string &name) const
    {
        return get_item(name);
    }
}