#include "dialog_context.h"
#include "file_dialog_window.h"
#include "dialog_window.h"
#include "control/window.h"
#include "core/ui_runtime.h"
#include "core/ui_runtime_state.h"
#include "client/dialog_future.h"
#include "serialization/property_encode.h"
#include "common/error.h"
#include <chrono>
#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace easyvrui
{
    using namespace std;

    shared_ptr<window> dialog_context::get_owner(window *owner)
    {
        auto &runtime = ui_runtime::get_current();

        if(owner)
        {
            auto selected = runtime.get_window_by_id(owner->get_id());
            REQUIRE((selected && (selected.get() == owner)) && runtime.is_interactable(*selected), error_key_t::invalid_dialog_owner);
            REQUIRE(!selected->get_auxiliary(), error_key_t::invalid_dialog_owner);
            return selected;
        }

        for(uint64_t id : {runtime.state->dispatch_window, runtime.state->loading_window, runtime.active})
        {
            auto selected = runtime.get_window_by_id(id);

            if(selected && !selected->get_auxiliary())
            {
                while(auto blocked = runtime.get_blocking_dialog(*selected))
                {
                    selected = blocked;
                }

                if(runtime.is_interactable(*selected))
                {
                    return selected;
                }
            }
        }

        for(auto iterator = runtime.window_list.rbegin();iterator != runtime.window_list.rend();iterator++)
        {
            auto selected = runtime.get_window_by_id(*iterator);

            if((selected && !selected->get_auxiliary()) && runtime.is_interactable(*selected))
            {
                return selected;
            }
        }

        return {};
    }

    bool dialog_context::is_cancelled(const json &value)
    {
        return value.is_null() || (value.is_string() && (value.get_ref<const string &>() == CANCEL_RESULT));
    }

    json dialog_context::wait(const shared_ptr<dialog_window> &dialog, window *owner)
    {
        auto &runtime = ui_runtime::get_current();
        REQUIRE(!runtime.get_component_session() && !runtime.component_registration_pending, error_key_t::invalid_input_provider_role);
        REQUIRE(!runtime.state->flushing, error_key_t::operation_failed, "dialog_wait_during_render");
        auto selected = get_owner(owner);
        shared_ptr<dialog_future> completion;

        try
        {
            if(selected)
            {
                completion = dialog->show_dialog(*selected);
            }
            else
            {
                weak_ptr<dialog_window> weak_dialog = dialog;

                completion = shared_ptr<dialog_future>(new dialog_future([weak_dialog, &runtime, &completion](optional<chrono::steady_clock::time_point> deadline)
                {
                    runtime.pump_message_list();

                    if(runtime.stopped)
                    {
                        completion->finish(nullptr);
                        return;
                    }

                    auto current = weak_dialog.lock();

                    if(current && !current->get_closed())
                    {
                        runtime.tick(0.0);
                        runtime.flush_window_list();

                        if(!current->get_closed() && !runtime.stopped)
                        {
                            runtime.wait_for_activity(deadline);
                        }
                    }
                }));

                weak_ptr<dialog_future> weak_completion = completion;

                dialog->on_closed += [weak_completion, weak_dialog](control_base &, event_data_t &)
                {
                    if(auto current = weak_completion.lock())
                    {
                        auto source = weak_dialog.lock();
                        current->finish(source ? source->get_result_value() : json(nullptr));
                    }
                };

                dialog->on_hidden += [weak_completion](control_base &, event_data_t &)
                {
                    if(auto current = weak_completion.lock())
                    {
                        current->finish(nullptr);
                    }
                };

                dialog->on_disposed += [weak_completion](control_base &, event_data_t &)
                {
                    if(auto current = weak_completion.lock())
                    {
                        current->finish(nullptr);
                    }
                };

                dialog->show();
            }

            class modal_dispatch_scope
            {
                private:
                    size_t &message_depth;
                    bool &input_completion;
                    bool &deferred_dispatch;
                    size_t previous_message_depth;
                    bool previous_input_completion;
                    bool previous_deferred_dispatch;

                public:
                    modal_dispatch_scope(size_t &depth, bool &completion, bool &dispatch) : message_depth(depth), input_completion(completion), deferred_dispatch(dispatch), previous_message_depth(exchange(depth, size_t{0u})), previous_input_completion(exchange(completion, false)), previous_deferred_dispatch(exchange(dispatch, false))
                    {
                    }

                    ~modal_dispatch_scope()
                    {
                        message_depth = previous_message_depth;
                        input_completion = previous_input_completion || input_completion;
                        deferred_dispatch = previous_deferred_dispatch;
                    }
            };

            json result;
            {
                modal_dispatch_scope scope(runtime.message_depth, runtime.input_completion_pending, runtime.state->dispatching_deferred_event);
                result = completion->get_result();
            }

            if(!dialog->get_closed() && !dialog->get_disposed())
            {
                dialog->close(nullptr, true);
            }

            return result;
        }
        catch(...)
        {
            auto failure = current_exception();

            try
            {
                dialog->close(nullptr, true);
            }
            catch(...)
            {
            }

            rethrow_exception(failure);
        }
    }

    void dialog_context::configure_file(file_dialog_window &dialog, const file_dialog_option_t &option)
    {
        if(!option.title.empty())
        {
            dialog.set_title(option.title);
        }

        if(!option.confirm_text.empty())
        {
            dialog.set_confirm_text(option.confirm_text);
        }

        if(!option.filter_list.empty())
        {
            dialog.set_filter_list(option.filter_list);
        }

        dialog.set_filter_index(option.filter_index);

        if(!option.directory.empty())
        {
            dialog.set_directory(option.directory.u32string());
        }

        dialog.set_filename(option.filename);
        dialog.set_navigation_callback(option.on_directory_changed, option.on_filter_index_changed);
        dialog.notify_navigation_state();
    }
}