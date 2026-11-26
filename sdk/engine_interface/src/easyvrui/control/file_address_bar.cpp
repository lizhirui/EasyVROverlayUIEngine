#include "file_address_bar.h"
#include "common/keyboard_key.h"
#include "button.h"
#include "combobox.h"
#include "control_collection.h"
#include "textbox.h"
#include "window.h"
#include "client/connection.h"
#include "core/ui_runtime.h"
#include "dialog/messagebox.h"
#include "easyvrui/application.h"
#include "easyvrui/common/require.h"
#include "driver/shell/shell_management.h"
#include "internal/control_access.h"
#include "localization/language_pack.h"
#include "render/render_context.h"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    class file_address_bar::arrow_menu : public combobox
    {
        private:
            static constexpr uint64_t MENU_WIDTH = 280u;
            file_address_bar &owner;
            weak_ptr<uint8_t> owner_lifetime;
            weak_ptr<uint8_t> breadcrumb_lifetime;
            filesystem::path ancestor;
            filesystem::path selected;
            vector<filesystem::path> path_list;
            bool overflow;
            uint64_t query_revision = 0u;

            bool has_navigation_owner() const
            {
                return (!owner_lifetime.expired() && !breadcrumb_lifetime.expired()) && (get_parent() == &owner);
            }

            void update_menu_item_list()
            {
                vector<u32string> text_list;
                text_list.reserve(path_list.size());
                int64_t current = -1;

                for(const auto &path : path_list)
                {
                    if(path == selected)
                    {
                        current = static_cast<int64_t>(text_list.size());
                    }

                    text_list.push_back(owner.get_entry_name(path));
                }

                get_item_list().assign(move(text_list));
                set_selected_index(current);
            }

            void request_server_share_list()
            {
                query_revision++;
                uint64_t revision = query_revision;
                weak_ptr<control_base> weak = get_retained_owner();
                auto dispatch = get_runtime().get_connection().get_dispatcher();
                path_list.clear();
                get_item_list().assign({U"…"});
                set_selected_index(-1);
                combobox::set_dropped_down(true);

                thread([weak, dispatch = move(dispatch), path = ancestor, revision]()
                {
                    vector<filesystem::path> result;
                    bool failed = false;

                    try
                    {
                        result = shell_management::get_server_share_list(path);
                        ranges::sort(result);
                    }
                    catch(const exception &)
                    {
                        failed = true;
                    }

                    dispatch([weak, revision, failed, result = move(result)]() mutable
                    {
                        auto menu = dynamic_pointer_cast<arrow_menu>(weak.lock());

                        if(((!menu || !menu->has_navigation_owner()) || (revision != menu->query_revision)) || !menu->get_dropped_down())
                        {
                            return;
                        }

                        if(failed)
                        {
                            menu->set_dropped_down(false);

                            if(auto surface = menu->get_runtime().get_owning_window(*menu))
                            {
                                show_messagebox(language_pack::get_current().get_text(U"dialog_read_directory_failed"), surface->get_title(), messagebox_icon_t::error, *surface);
                            }
                        }
                        else if(result.empty())
                        {
                            menu->set_dropped_down(false);
                        }
                        else
                        {
                            menu->path_list = move(result);
                            menu->update_menu_item_list();
                        }
                    });
                })

                .detach();
            }

        protected:
            uint64_t get_dropdown_width() const override
            {
                return MENU_WIDTH;
            }

            void render(render_context &context) const override
            {
                auto rectangle = context.get_rectangle(*this);
                context.draw_control(*this);
                context.draw_text(overflow ? U"<<" : U">", get_font(), rectangle, get_foreground_color(), true);
            }

            void accept_dropdown_item(int64_t index) override
            {
                if((index >= 0) && (static_cast<size_t>(index) < path_list.size()))
                {
                    auto path = path_list[static_cast<size_t>(index)];
                    combobox::set_dropped_down(false);

                    if(has_navigation_owner())
                    {
                        owner.navigate_to(path);
                    }
                }
            }

        public:
            arrow_menu(const u32string &name, file_address_bar &owner, filesystem::path ancestor, filesystem::path selected, vector<filesystem::path> path_list, bool overflow) : combobox(name), owner(owner), owner_lifetime(control_access::get_dispatch_token(owner)), breadcrumb_lifetime(owner.breadcrumb_lifetime), ancestor(move(ancestor)), selected(move(selected)), path_list(move(path_list)), overflow(overflow)
            {
                on_key_down += [this](control_base &, key_event_args_t &event)
                {
                    auto key = parse_keyboard_key(event.key);

                    if((key == keyboard_key_t::enter) || (key == keyboard_key_t::space))
                    {
                        event.handled = true;

                        if(get_dropped_down() && (get_selected_index() >= 0))
                        {
                            accept_dropdown_item(get_selected_index());
                        }
                        else
                        {
                            set_dropped_down(true);
                        }
                    }
                };
            }

            void set_dropped_down(bool value) override
            {
                if(value && !get_dropped_down())
                {
                    if(!has_navigation_owner())
                    {
                        return;
                    }

                    if(!overflow)
                    {
                        if(shell_management::is_server_root(ancestor))
                        {
                            request_server_share_list();
                            return;
                        }

                        path_list = owner.get_subdirectory_path_list(ancestor);
                    }

                    if(!has_navigation_owner())
                    {
                        return;
                    }

                    update_menu_item_list();
                }

                combobox::set_dropped_down(value);
            }
    };

    file_address_bar::file_address_bar(const u32string &name, shared_ptr<textbox> editor) : panel(name), editor(move(editor))
    {
        REQUIRE(this->editor != nullptr, error_key_t::operation_failed);
        this->editor->set_visible(false);

        focus_subscription = this->editor->on_focus_out.add([this](control_base &, event_args_t &)
        {
            finish_editing();
        });

        key_subscription = this->editor->on_key_down.add([this](control_base &, key_event_args_t &event)
        {
            editor_key_down(event);
        });
    }

    file_address_bar::~file_address_bar()
    {
        breadcrumb_lifetime.reset();
        editor->on_key_down.remove(key_subscription);
        editor->on_focus_out.remove(focus_subscription);
    }

    void file_address_bar::configure_navigation(function<bool(const u32string &)> handler, const u32string &root_text, function<vector<filesystem::path>()> root_reader)
    {
        navigate = move(handler);
        computer_text = root_text;
        list_root = move(root_reader);
        build_breadcrumb();
    }

    u32string file_address_bar::get_path_text(const filesystem::path &path) const
    {
        return path.empty() ? computer_text : path.u32string();
    }

    u32string file_address_bar::get_entry_name(const filesystem::path &path) const
    {
        return path.filename().empty() ? get_path_text(path) : path.filename().u32string();
    }

    vector<filesystem::path> file_address_bar::get_subdirectory_path_list(const filesystem::path &path) const
    {
        if(path.empty())
        {
            return list_root ? list_root() : vector<filesystem::path>{};
        }

        vector<filesystem::path> result;
        error_code error;
        filesystem::directory_iterator entry(path, filesystem::directory_options::skip_permission_denied, error);

        for(;!error && (entry != filesystem::directory_iterator{});entry.increment(error))
        {
            error_code entry_error;

            if(entry->is_directory(entry_error))
            {
                result.push_back(entry->path());
            }
        }

        ranges::sort(result);
        return result;
    }

    void file_address_bar::build_breadcrumb()
    {
        static constexpr uint64_t ARROW_WIDTH = 28u;
        static constexpr uint64_t EDIT_WIDTH = 32u;
        static constexpr uint64_t MAXIMUM_CRUMB_WIDTH = 240u;
        static constexpr double TEXT_PADDING = 20.0;
        auto &child_list = get_control_list();
        breadcrumb_lifetime = make_shared<uint8_t>(uint8_t{});
        weak_ptr<uint8_t> lifetime = breadcrumb_lifetime;
        auto owner_lifetime = control_access::get_dispatch_token(*this);
        child_list.clear();
        auto rectangle = get_rect();
        auto font = editor->get_font();
        vector<filesystem::path> path_list;

        if(!computer_text.empty())
        {
            path_list.emplace_back();
        }

        if(!directory.empty())
        {
            auto path = directory.root_path();

            if(!path.empty())
            {
                path_list.push_back(shell_management::is_server_root(path) ? path.root_name().make_preferred() : path);
            }

            for(const auto &part : directory.relative_path())
            {
                if(!part.empty())
                {
                    path /= part;
                    path_list.push_back(path);
                }
            }
        }

        vector<uint64_t> width_list;
        uint64_t available = rectangle.width - min(rectangle.width, EDIT_WIDTH);
        uint64_t limit = available;
        uint64_t used = 0u;

        for(const auto &path : path_list)
        {
            uint64_t width = static_cast<uint64_t>(min(static_cast<double>(MAXIMUM_CRUMB_WIDTH), measure_text(get_entry_name(path), font) + TEXT_PADDING));
            width_list.push_back(width + ARROW_WIDTH);
            used += width_list.back();
        }

        size_t first = 0u;

        if(used > limit)
        {
            limit -= min(limit, ARROW_WIDTH);

            while((used > limit) && ((first + 1u) < path_list.size()))
            {
                used -= width_list[first];
                first++;
            }
        }

        uint64_t left = 0u;

        auto add_arrow = [&](const filesystem::path &path, const filesystem::path &selected, vector<filesystem::path> menu_list, uint64_t space, bool overflow)
        {
            uint64_t width = min(ARROW_WIDTH, space);

            if(width == 0u)
            {
                return;
            }

            auto arrow = make_shared<arrow_menu>(U"arrow_" + filesystem::path(to_string(left)).u32string(), *this, path, selected, move(menu_list), overflow);
            arrow->set_rect({left, 0u, width, rectangle.height});
            arrow->set_font(font);
            child_list.add(arrow);
            left += width;
        };

        if(first != 0u)
        {
            auto end = path_list.begin() + static_cast<ptrdiff_t>(first);
            add_arrow({}, {}, vector<filesystem::path>(path_list.begin(), end), available, true);
        }

        for(size_t index = first;index < path_list.size();index++)
        {
            uint64_t space = available - min(left, available);
            uint64_t width = min(width_list[index] - ARROW_WIDTH, space - min(space, ARROW_WIDTH));

            if(width == 0u)
            {
                break;
            }

            auto path = path_list[index];
            auto crumb = make_shared<button>(U"crumb_" + filesystem::path(to_string(index)).u32string());
            crumb->set_text(get_entry_name(path));
            crumb->set_font(font);
            crumb->set_rect({left, 0u, width, rectangle.height});

            crumb->on_click += [this, lifetime, owner_lifetime, path](control_base &source, event_args_t &)
            {
                if((!lifetime.expired() && !owner_lifetime.expired()) && (source.get_parent() == this))
                {
                    navigate_to(path);
                }
            };

            child_list.add(crumb);
            left += width;
            add_arrow(path, ((index + 1u) < path_list.size()) ? path_list[index + 1u] : filesystem::path{}, {}, space - width, false);
        }

        auto blank = make_shared<button>(U"button_edit_address");
        blank->set_rect({left, 0u, rectangle.width - left, rectangle.height});

        blank->on_click += [this, lifetime, owner_lifetime](control_base &source, event_args_t &)
        {
            if((!lifetime.expired() && !owner_lifetime.expired()) && (source.get_parent() == this))
            {
                start_editing();
            }
        };

        child_list.add(blank);
    }

    void file_address_bar::set_directory(const filesystem::path &value)
    {
        directory = value;
        editor->set_text(get_path_text(directory));
        build_breadcrumb();
        finish_editing();
    }

    void file_address_bar::set_rect(const rectangle_t &value)
    {
        panel::set_rect(value);
        editor->set_rect(value);
        build_breadcrumb();
    }

    void file_address_bar::start_editing()
    {
        auto previous = get_retained_owner();

        for(auto child : get_control_list().get_item_list())
        {
            if(auto menu = dynamic_cast<arrow_menu *>(child))
            {
                menu->set_dropped_down(false);
            }
        }

        editing = true;
        editor->set_text(get_path_text(directory));
        editor->set_visible(true);
        set_visible(false);
        editor->focus();
        editor->select(0u, static_cast<uint64_t>(editor->get_text().size()));
    }

    void file_address_bar::finish_editing()
    {
        if(!editing)
        {
            return;
        }

        editing = false;
        editor->set_text(get_path_text(directory));
        editor->set_visible(false);
        set_visible(true);
    }

    bool file_address_bar::submit_address()
    {
        auto previous = get_retained_owner();

        if(navigate && navigate(editor->get_text()))
        {
            finish_editing();
            return true;
        }

        return false;
    }

    void file_address_bar::navigate_to(const filesystem::path &path)
    {
        auto retained = get_retained_owner();

        if(navigate)
        {
            navigate(get_path_text(path));
        }
    }

    void file_address_bar::editor_key_down(key_event_args_t &event)
    {
        bool shortcut = (!event.shift && !event.meta) && (((event.ctrl && !event.alt) && (event.key == U"l")) || ((event.alt && !event.ctrl) && (event.key == U"d")));

        if(shortcut)
        {
            event.handled = true;
            start_editing();
        }
        else if(event.key == U"Escape")
        {
            event.handled = true;
            finish_editing();
        }
        else if((event.key == U"Enter") || (event.key == U"Return"))
        {
            event.handled = true;
            submit_address();
        }
    }
}