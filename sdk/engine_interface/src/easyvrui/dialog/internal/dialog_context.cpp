#include "dialog_context.h"
#include "easyvrui/common/require.h"
#include "file_dialog_window.h"
#include "dialog_window.h"
#include "messagebox_window.h"
#include "control/window.h"
#include "core/ui_runtime.h"
#include "core/ui_runtime_state.h"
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

    mutex dialog_context::remembered_directory_mutex;
    filesystem::path dialog_context::remembered_directory;

    filesystem::path dialog_context::get_remembered_directory()
    {
        lock_guard lock(remembered_directory_mutex);
        return remembered_directory;
    }

    void dialog_context::remember_directory(const filesystem::path &directory)
    {
        lock_guard lock(remembered_directory_mutex);
        remembered_directory = directory;
    }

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

    dialog_result_t dialog_context::wait(const shared_ptr<dialog_window> &dialog, window *owner)
    {
        auto &runtime = ui_runtime::get_current();
        REQUIRE(!runtime.get_component_session() && !runtime.component_registration_pending, error_key_t::invalid_input_provider_role);
        auto selected = get_owner(owner);
        return selected ? dialog->show_dialog(*selected) : runtime.show_dialog(*dialog, nullptr);
    }

    void dialog_context::show_message(const u32string &message, const u32string &title, messagebox_icon_t icon, window &owner)
    {
        auto &runtime = ui_runtime::get_current();
        static constexpr char32_t NAME[] = U"notification_messagebox";
        auto target = runtime.get_window_by_id(owner.get_id());

        if(!target || target->get_auxiliary())
        {
            return;
        }

        while(auto blocking = runtime.get_blocking_dialog(*target))
        {
            target = move(blocking);
        }

        if(auto current = dynamic_pointer_cast<messagebox_window>(target); current && (current->get_name() == NAME))
        {
            current->set_message(message);
            current->set_title(title);
            current->set_icon(icon);
            return;
        }

        if(!runtime.is_interactable(*target) || target->get_auxiliary())
        {
            return;
        }

        auto dialog = make_shared<messagebox_window>(NAME);
        dialog->set_message(message);
        dialog->set_title(title);
        dialog->set_icon(icon);
        runtime.begin_dialog(*dialog, target.get());
    }

    void dialog_context::configure_file(file_dialog_window &dialog, const std::u32string &title, const std::filesystem::path &initial_directory, const std::u32string &initial_filename, const std::vector<file_filter_t> &filter_list, std::size_t filter_index, const std::u32string &confirm_text, const std::function<void(const std::filesystem::path &)> &directory_changed, const std::function<void(std::size_t)> &filter_changed)
    {
        if(!title.empty())
        {
            dialog.set_title(title);
        }

        if(!confirm_text.empty())
        {
            dialog.set_confirm_text(confirm_text);
        }

        if(!filter_list.empty())
        {
            dialog.set_filter_list(filter_list);
        }

        dialog.set_filter_index(filter_index);

        if(!initial_directory.empty())
        {
            dialog.set_directory(initial_directory.u32string());
        }
        else if(auto directory = get_remembered_directory(); !directory.empty())
        {
            error_code error;

            if(filesystem::is_directory(directory, error))
            {
                dialog.set_directory(directory.u32string());
            }
        }

        dialog.set_filename(initial_filename);
        dialog.set_navigation_callback(directory_changed, filter_changed);
        dialog.notify_navigation_state();
    }
}