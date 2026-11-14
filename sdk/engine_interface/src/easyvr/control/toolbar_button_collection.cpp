#include "toolbar_button_collection.h"
#include "toolbar.h"
#include "control.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <algorithm>
#include <iterator>
#include <exception>
#include <utility>

using namespace std;

namespace easyvr
{
    toolbar_button_collection::toolbar_button_collection(toolbar &owner) : owner(&owner)
    {
    }

    toolbar_button_collection::~toolbar_button_collection()
    {
        for(const auto &item : entry_list)
        {
            item->owner = nullptr;
            item->render_node.reset();
        }
    }

    size_t toolbar_button_collection::get_size() const
    {
        return entry_list.size();
    }

    bool toolbar_button_collection::is_empty() const
    {
        return entry_list.empty();
    }

    bool toolbar_button_collection::contains(const toolbar_button &item) const
    {
        auto found = name_map.find(item.get_name());
        return (found != name_map.end()) && (found->second == &item);
    }

    bool toolbar_button_collection::contains(const u32string &name) const
    {
        return name_map.contains(name);
    }

    toolbar_button &toolbar_button_collection::get_item(size_t index) const
    {
        return *entry_list.at(index);
    }

    toolbar_button &toolbar_button_collection::get_item(const u32string &name) const
    {
        return *name_map.at(name);
    }

    size_t toolbar_button_collection::get_index(const toolbar_button &item) const
    {
        auto found = ranges::find_if(entry_list, [&item](const auto &entry)
        {
            return entry.get() == &item;
        });

        REQUIRE(found != entry_list.end(), error_key_t::item_not_in_collection);
        return static_cast<size_t>(distance(entry_list.begin(), found));
    }

    vector<toolbar_button *> toolbar_button_collection::get_item_list() const
    {
        vector<toolbar_button *> result;
        result.reserve(entry_list.size());

        for(const auto &item : entry_list)
        {
            result.push_back(item.get());
        }

        return result;
    }

    void toolbar_button_collection::insert(size_t index, shared_ptr<toolbar_button> item)
    {
        REQUIRE(item != nullptr, error_key_t::control_required);
        REQUIRE(!item->get_disposed(), error_key_t::operation_failed, "toolbar_button_disposed");
        REQUIRE(item->owner == nullptr, error_key_t::control_has_parent);
        REQUIRE(!name_map.contains(item->get_name()), error_key_t::duplicate_control_name, convert_u32str_to_str(item->get_name()));
        REQUIRE(!owner->get_control_list().contains(item->get_name()), error_key_t::duplicate_control_name, convert_u32str_to_str(item->get_name()));
        auto change = owner->get_change_guard();
        index = min(index, entry_list.size());
        name_map.emplace(item->get_name(), item.get());

        try
        {
            entry_list.insert(entry_list.begin() + static_cast<ptrdiff_t>(index), item);
        }
        catch(...)
        {
            name_map.erase(item->get_name());
            throw;
        }

        item->owner = owner;

        try
        {
            owner->refresh_button(*item);
        }
        catch(...)
        {
            auto node = move(item->render_node);
            item->owner = nullptr;
            name_map.erase(item->get_name());
            auto found = ranges::find(entry_list, item);

            if(found != entry_list.end())
            {
                entry_list.erase(found);
            }

            if(node && owner->get_control_list().contains(*node))
            {
                try
                {
                    owner->get_control_list().remove(*node);
                }
                catch(...)
                {
                }
            }

            throw;
        }
    }

    toolbar_button &toolbar_button_collection::insert(size_t index, const u32string &name)
    {
        auto item = make_shared<toolbar_button>(name);
        insert(index, item);
        return *item;
    }

    void toolbar_button_collection::add(shared_ptr<toolbar_button> item)
    {
        insert(entry_list.size(), move(item));
    }

    toolbar_button &toolbar_button_collection::add(const u32string &name)
    {
        return insert(entry_list.size(), name);
    }

    shared_ptr<toolbar_button> toolbar_button_collection::remove(size_t index)
    {
        auto item = entry_list.at(index);
        auto change = owner->get_change_guard();
        auto node = move(item->render_node);
        item->owner = nullptr;
        entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
        name_map.erase(item->get_name());

        if(node && owner->get_control_list().contains(*node))
        {
            owner->get_control_list().remove(*node);
        }

        return item;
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
        auto change = owner->get_change_guard();
        auto removed = move(entry_list);
        entry_list.clear();
        name_map.clear();
        vector<shared_ptr<control>> node_list;

        for(const auto &item : removed)
        {
            node_list.push_back(move(item->render_node));
            item->owner = nullptr;
        }

        exception_ptr failure;

        for(const auto &node : node_list)
        {
            if(node && owner->get_control_list().contains(*node))
            {
                try
                {
                    owner->get_control_list().remove(*node);
                }
                catch(...)
                {
                    if(!failure)
                    {
                        failure = current_exception();
                    }
                }
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }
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