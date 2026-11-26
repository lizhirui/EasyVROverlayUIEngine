#include "control_base.h"
#include "easyvrui/common/require.h"
#include "common/value_validation.h"
#include "common/value.h"
#include "core/ui_runtime.h"
#include "text_editor.h"
#include "window.h"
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

namespace easyvrui
{
    using namespace std;

    control_base::control_base(const u32string &name, const u32string &type) : NAME(name), TYPE(type), owner_runtime(&ui_runtime::get_current()), owner_thread(this_thread::get_id()), runtime_lifetime(owner_runtime->lifetime), dispatch_lifetime(make_shared<uint8_t>(uint8_t{})), dispatch_token(dispatch_lifetime)
    {
        validate_name(this->NAME);
        owner_dispatcher = owner_runtime->get_connection().get_dispatcher();
        owner_runtime->register_control(*this);
        object_id = owner_runtime->get_id(*this);
    }

    const u32string &control_base::get_name() const
    {
        return NAME;
    }

    const u32string &control_base::get_type() const
    {
        return TYPE;
    }

    const u32string &control_base::get_tag() const
    {
        return tag;
    }

    void control_base::set_tag(const u32string &value)
    {
        auto retained = get_retained_owner();

        if(tag == value)
        {
            return;
        }

        auto previous = tag;
        tag = value;
        notify_property_changed(U"tag", previous, value, nullptr, false);
        event_args_t event;
        on_tag_changed.call(*this, event);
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
        REQUIRE((!disposed && !disposing) && (!owner.disposed && !owner.disposing), error_key_t::object_disposed);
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
        auto former_owner = has_runtime ? owner_runtime->get_owning_window(*this) : nullptr;
        parent = nullptr;

        if(has_runtime && (previous != nullptr))
        {
            previous->invalidate();
        }

        if(has_runtime)
        {
            owner_runtime->cancel_control(get_id(), former_owner ? owner_runtime->get_id(*former_owner) : uint64_t{});
        }
    }

    void control_base::process_input(control_input_event_args_t &)
    {
    }

    shared_ptr<control_base> control_base::get_retained_owner()
    {
        get_runtime();
        return weak_from_this().lock();
    }

    bool control_base::notify_property_changed(u32string_view name, bool changed, event_container<event_args_t> *specific, bool redraw)
    {
        auto retained = get_retained_owner();

        if(!changed)
        {
            return false;
        }

        if(redraw)
        {
            invalidate();
        }

        property_changed_event_args_t property{{}, u32string(name)};
        on_property_changed.call(*this, property);

        if(specific)
        {
            event_args_t event;
            specific->call(*this, event);
        }

        return true;
    }
}