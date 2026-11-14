#include "control_base.h"
#include "common/value.h"
#include "core/ui_runtime.h"
#include "text_editor.h"
#include "client/connection.h"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace easyvr
{
    using namespace std;

    control_base::control_base(const u32string &name, const u32string &type) : NAME(name), TYPE(type), owner_runtime(&ui_runtime::get_current()), owner_thread(this_thread::get_id()), runtime_lifetime(owner_runtime->lifetime), dispatch_lifetime(make_shared<uint8_t>(uint8_t{})), dispatch_token(dispatch_lifetime)
    {
        validate_name(this->NAME);
        owner_runtime->register_control(*this);
        object_id = owner_runtime->get_id(*this);
        owner_dispatcher = owner_runtime->get_connection().get_dispatcher();
    }

    const u32string &control_base::get_name() const
    {
        return NAME;
    }

    const u32string &control_base::get_type() const
    {
        return TYPE;
    }

    void control_base::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });
    }

    void control_base::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void control_base::process_property_change(event_data_t &event)
    {
        on_property_changed.call(*this, event);
    }

    control_base::~control_base()
    {
        dispatch_lifetime.reset();

        if(!runtime_lifetime.expired())
        {
            assert(owner_thread == this_thread::get_id());
            owner_runtime->unregister_control(*this);
        }
    }

    uint64_t control_base::get_id() const
    {
        return object_id;
    }

    control_base *control_base::get_parent() const
    {
        return parent;
    }

    bool control_base::get_disposed() const
    {
        return disposed;
    }

    text_editor *control_base::get_editor()
    {
        return nullptr;
    }

    const text_editor *control_base::get_editor() const
    {
        return nullptr;
    }

    void control_base::invalidate()
    {
        get_runtime().notify_changed(*this);
    }

    void control_base::dispose()
    {
        auto &runtime = get_runtime();
        dispatch_lifetime.reset();
        auto retained = weak_from_this().lock();
        runtime.destroy(retained ? retained : runtime.object_map.at(get_id()));
    }

    void control_base::begin_invoke(function<void()> callback)
    {
        REQUIRE(static_cast<bool>(callback), error_key_t::callable_required, "begin_invoke");
        auto lifetime = dispatch_token;

        owner_dispatcher([lifetime, callback = std::move(callback)]()
        {
            if(auto retained = lifetime.lock())
            {
                callback();
            }
        });
    }

    void control_base::require_owner_thread() const
    {
        REQUIRE(owner_thread == this_thread::get_id(), error_key_t::owning_thread_required);
    }

    bool control_base::get_has_runtime() const noexcept
    {
        return !runtime_lifetime.expired();
    }

    ui_runtime &control_base::get_runtime() const
    {
        require_owner_thread();
        REQUIRE(!runtime_lifetime.expired(), error_key_t::service_stopped);
        return *owner_runtime;
    }

    void control_base::initialize_text_editor(text_editor &editor)
    {
        auto &runtime = get_runtime();
        editor.set_measure_handler(runtime.measure);
        editor.set_hit_test_handler(runtime.text_hit_test);
    }

    void control_base::attach_parent(control_base &owner)
    {
        require_owner_thread();
        REQUIRE(owner_runtime == owner.owner_runtime, error_key_t::client_mismatch);
        REQUIRE(!disposed && !owner.disposed, error_key_t::object_disposed);
        REQUIRE(parent == nullptr, error_key_t::control_has_parent);
        auto ancestor = &owner;

        while(ancestor != nullptr)
        {
            REQUIRE(ancestor != this, error_key_t::cyclic_control_hierarchy);
            ancestor = ancestor->parent;
        }

        parent = &owner;
        invalidate();
    }

    void control_base::detach_parent()
    {
        bool has_runtime = get_has_runtime();

        if(has_runtime)
        {
            require_owner_thread();
        }

        auto previous = parent;
        parent = nullptr;

        if(has_runtime && (previous != nullptr))
        {
            previous->invalidate();
        }

        if(has_runtime)
        {
            owner_runtime->cancel_control(get_id());
        }
    }

    void control_base::process_input(event_data_t &)
    {
    }

    property_change_guard control_base::get_change_guard()
    {
        return property_change_guard(*this);
    }

    void control_base::begin_change()
    {
        get_runtime();

        if(change_depth++ == 0u)
        {
            try
            {
                property_container previous;
                get_property_container(previous);
                previous_property_container = std::move(previous);
            }
            catch(...)
            {
                change_depth--;
                throw;
            }
        }
    }

    void control_base::finish_change()
    {
        auto retained = weak_from_this().lock();

        if(--change_depth != 0u)
        {
            return;
        }

        property_container current;
        get_property_container(current);
        auto previous = std::move(previous_property_container);
        bool invalidated = false;

        for(const auto &[key, value] : current.get_item_list())
        {
            if(!previous.contains(key) || (previous.get_value(key) == value))
            {
                continue;
            }

            if(!invalidated && get_is_visual_property(key))
            {
                invalidate();
                invalidated = true;
            }

            event_data_t event{*this, {}, key + U"_changed"};
            event.data.insert(U"property", key);
            event.data.insert(U"old", previous.get_value(key));
            event.data.insert(U"new", value);
            process_property_change(event);
        }

        process_change_completed(previous, current);
    }

    void control_base::process_change_completed(const property_container &, const property_container &)
    {
    }

    bool control_base::get_is_visual_property(const u32string &) const
    {
        return true;
    }
}