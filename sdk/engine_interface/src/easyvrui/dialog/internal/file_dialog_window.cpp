#include "file_dialog_window.h"
#include "common/keyboard_key.h"
#include "../messagebox.h"
#include "easyvrui/common/require.h"
#include "internal/control_access.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "control/button.h"
#include "control/combobox.h"
#include "control/control_collection.h"
#include "control/file_address_bar.h"
#include "control/label.h"
#include "control/listview.h"
#include "control/textbox.h"
#include "common/value.h"
#include "driver/shell/shell_management.h"
#include "driver/shell/shell_file_loader.h"
#include "core/ui_runtime.h"
#include "client/connection.h"
#include "localization/language_pack.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <limits>
#include <set>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    void file_dialog_window::button_up_click()
    {
        auto parent_directory = current_directory.parent_path();

        if(!parent_directory.empty() && (parent_directory != current_directory))
        {
            set_directory(convert_wstr_to_u32str(parent_directory.wstring()));
        }
    }

    void file_dialog_window::button_go_click()
    {
        if(pending_directory)
        {
            auto value = exchange(pending_directory, nullopt);
            set_directory(*value);
            return;
        }

        address_bar->submit_address();
    }

    filesystem::path file_dialog_window::get_file_path_from_text() const
    {
        filesystem::path value(convert_u32str_to_wstr(filename_textbox->get_text()));

        if(!management->is_file_path_valid(value))
        {
            return {};
        }

        if(value.is_relative())
        {
            value = current_directory / value;
        }

        return value.lexically_normal();
    }

    void file_dialog_window::configure_multi_select(bool value)
    {
        entry_listview->set_multi_select(value);
    }

    filesystem::path file_dialog_window::get_entry_path(int64_t row) const
    {
        return ((row >= 0) && (static_cast<size_t>(row) < entry_path_list.size())) ? entry_path_list[static_cast<size_t>(row)] : filesystem::path{};
    }

    vector<filesystem::path> file_dialog_window::get_selected_file_list() const
    {
        const auto &collection = entry_listview->get_item_list();
        const auto &selected = entry_listview->get_selected_item_list();
        unordered_set<const listview_item *> selected_set;
        selected_set.reserve(selected.size());

        for(const auto &item : selected)
        {
            selected_set.insert(item.get());
        }

        vector<filesystem::path> result;
        result.reserve(selected.size());

        if(selected_set.empty())
        {
            return result;
        }

        for(size_t index = 0u;index < entry_path_list.size();index++)
        {
            if(selected_set.contains(collection[index].get()))
            {
                result.push_back(entry_path_list[index]);
            }
        }

        return result;
    }

    bool file_dialog_window::try_confirm_selection()
    {
        return false;
    }

    void file_dialog_window::button_confirm_click()
    {
        if((!get_visible() || get_closed()) || get_disposed())
        {
            return;
        }

        if(try_confirm_selection())
        {
            return;
        }

        if(filename_textbox->get_text().empty())
        {
            int64_t index = entry_listview->get_selected_index();
            error_code selection_error;
            auto selected = get_entry_path(index);

            if((!selected.empty() && filesystem::is_directory(selected, selection_error)) && !selection_error)
            {
                set_directory(selected.u32string());
                return;
            }

            reset_file_choice();
            show_dialog_error(language_pack::get_current().get_text(U"dialog_select_filename"));
            return;
        }

        filesystem::path value;

        try
        {
            value = get_file_path_from_text();
            error_code directory_error;

            if(!value.empty() && filesystem::is_directory(value, directory_error))
            {
                set_directory(convert_wstr_to_u32str(value.wstring()));
                return;
            }

            value = prepare_file_path(value);
        }
        catch(const exception &)
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_invalid_filename"));
            return;
        }

        if(value.empty())
        {
            reset_file_choice();
            show_dialog_error(language_pack::get_current().get_text(U"dialog_invalid_filename"));
            return;
        }

        error_code error;
        bool exists = filesystem::exists(value, error);

        if(exists && filesystem::is_directory(value, error))
        {
            set_directory(convert_wstr_to_u32str(value.wstring()));
            return;
        }

        if(error || value.filename().empty())
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_invalid_filename"));
            return;
        }

        auto parent_directory = value.parent_path();

        if(!filesystem::is_directory(parent_directory, error) || error)
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_parent_unavailable"));
            return;
        }

        if(!accept_file_path(value))
        {
            return;
        }

        selected_path = convert_wstr_to_u32str(value.wstring());

        if(!complete(dialog_result_t::ok))
        {
            selected_path.clear();
        }
    }

    void file_dialog_window::button_cancel_click()
    {
        selected_path.clear();
        reset_file_choice();
        close();
    }

    void file_dialog_window::confirm_file_choice()
    {
        button_confirm_click();
    }

    void file_dialog_window::place_listview_selection_changed()
    {
        int64_t index = place_listview->get_selected_index();

        if((index < 0) || (static_cast<size_t>(index) >= place_path_list.size()))
        {
            return;
        }

        set_directory(convert_wstr_to_u32str(place_path_list[static_cast<size_t>(index)].wstring()));
    }

    void file_dialog_window::entry_listview_selection_changed()
    {
        int64_t index = entry_listview->get_selected_index();
        auto value = get_entry_path(index);

        if(value.empty())
        {
            return;
        }

        error_code error;
        bool directory = filesystem::is_directory(value, error);

        if(error)
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_entry_unavailable"));
        }
        else
        {
            filename_textbox->set_text(directory ? u32string{} : convert_wstr_to_u32str(value.filename().wstring()));
            reset_file_choice();
        }
    }

    void file_dialog_window::entry_listview_double_click()
    {
        int64_t index = entry_listview->get_selected_index();
        auto value = get_entry_path(index);

        if(value.empty())
        {
            return;
        }

        error_code error;

        if(filesystem::is_directory(value, error) && !error)
        {
            set_directory(convert_wstr_to_u32str(value.wstring()));
        }
        else if(error)
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_entry_unavailable"));
        }
        else if(!try_confirm_selection())
        {
            filename_textbox->set_text(convert_wstr_to_u32str(value.filename().wstring()));
            button_confirm_click();
        }
    }

    bool file_dialog_window::refresh_entry_list(const filesystem::path &directory)
    {
        reset_file_choice();
        entry_listview->clear_selection();
        entry_path_list.clear();
        entry_display_index_list.clear();
        entry_listview->get_item_list().clear();
        control_access::set_scroll_offset(*(entry_listview), 0u);
        control_access::set_horizontal_scroll_offset(*(entry_listview), 0u);
        bool path_changed = current_directory != directory;
        current_directory = directory;

        if((path_changed && directory_changed) && !current_directory.empty())
        {
            directory_changed(current_directory);
        }

        if(directory_history.empty())
        {
            directory_history.push_back(directory);
            directory_history_index = 0u;
        }
        else if(directory_history[directory_history_index] != directory)
        {
            directory_history.erase(directory_history.begin() + static_cast<ptrdiff_t>(directory_history_index + 1u), directory_history.end());
            directory_history.push_back(directory);
            directory_history_index = directory_history.size() - 1u;
        }

        refresh_navigation_button();
        address_bar->set_directory(current_directory);
        filename_textbox->set_text(U"");
        loading_status_active = true;
        directory_loading = true;
        entry_generation = loader->request_directory(directory);
        return true;
    }

    void file_dialog_window::apply_loader_batch(const shell_file_batch_t &batch)
    {
        auto retained = weak_from_this().lock();
        auto lifetime = loader->get_lifetime_token();

        if(get_closed() || get_disposed())
        {
            return;
        }

        bool place = ((batch.type == shell_file_batch_type_t::place_base) || (batch.type == shell_file_batch_type_t::place_detail)) || (batch.type == shell_file_batch_type_t::place_failed);

        if(batch.generation != (place ? place_generation : entry_generation))
        {
            return;
        }

        if((batch.type == shell_file_batch_type_t::entry_failed) || (batch.type == shell_file_batch_type_t::place_failed))
        {
            if(!place)
            {
                directory_loading = false;
            }

            if(!place && loading_status_active)
            {
                show_dialog_error(language_pack::get_current().get_text(U"dialog_read_directory_failed"));
            }

            return;
        }

        if(!batch.entry_list || (!place && (batch.directory != current_directory)))
        {
            return;
        }

        auto is_current = [this, lifetime, place, generation = batch.generation]()
        {
            return ((!lifetime.expired() && !get_closed()) && !get_disposed()) && (generation == (place ? place_generation : entry_generation));
        };

        auto item_owner = place ? place_listview : entry_listview;
        auto &item = *item_owner;
        auto &collection = item.get_item_list();
        auto &path_list = place ? place_path_list : entry_path_list;
        bool base = (batch.type == shell_file_batch_type_t::entry_base) || (batch.type == shell_file_batch_type_t::place_base);

        if(base)
        {
            item.clear_selection();

            if(!is_current())
            {
                return;
            }

            vector<shared_ptr<listview_item>> row_list;
            row_list.reserve(batch.entry_list->size());
            path_list.clear();
            path_list.reserve(batch.entry_list->size());

            if(!place)
            {
                entry_display_index_list.assign(batch.entry_list->size(), numeric_limits<size_t>::max());
            }

            for(const auto &entry : *batch.entry_list)
            {
                if(!place)
                {
                    if(!entry.directory && !is_filter_match(entry.path))
                    {
                        continue;
                    }

                    if(entry.index >= entry_display_index_list.size())
                    {
                        continue;
                    }

                    entry_display_index_list[entry.index] = row_list.size();
                }

                vector<u32string> cell_list;
                cell_list.push_back(convert_wstr_to_u32str(entry.path.filename().empty() ? entry.path.wstring() : entry.path.filename().wstring()));

                if(!place)
                {
                    cell_list.push_back(U"");
                    cell_list.push_back(language_pack::get_current().get_text(entry.directory ? U"dialog_folder" : U"dialog_file"));
                    cell_list.push_back(U"");
                }

                row_list.push_back(make_shared<listview_item>(move(cell_list)));
                path_list.push_back(entry.path);
            }

            collection.assign(move(row_list));
        }
        else
        {
            for(const auto &entry : *batch.entry_list)
            {
                size_t display_index = entry.index;

                if(!place)
                {
                    if(entry.index >= entry_display_index_list.size())
                    {
                        continue;
                    }

                    display_index = entry_display_index_list[entry.index];
                }

                if(((display_index >= collection.get_size()) || (display_index >= path_list.size())) || (path_list[display_index] != entry.path))
                {
                    continue;
                }

                auto row = collection[display_index];
                row->set_icon(entry.information.icon);
                auto &cell = row->get_cell_list();

                if(!entry.information.display_name.empty())
                {
                    cell.set_cell(0u, convert_wstr_to_u32str(entry.information.display_name));
                }

                if(!place)
                {
                    cell.set_cell(1u, convert_wstr_to_u32str(entry.modified_text));

                    if(!entry.information.type_name.empty())
                    {
                        cell.set_cell(2u, convert_wstr_to_u32str(entry.information.type_name));
                    }

                    cell.set_cell(3u, convert_wstr_to_u32str(entry.size_text));
                }
            }
        }

        if(!is_current())
        {
            return;
        }

        if(!place && batch.complete)
        {
            directory_loading = false;
        }

        if(((!place && batch.complete) && batch.skipped) && loading_status_active)
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_some_entry_unavailable"));
        }
    }

    void file_dialog_window::cancel_loading()
    {
        entry_generation = 0u;
        place_generation = 0u;
        directory_loading = false;
        loading_status_active = false;

        if(loader)
        {
            loader->cancel_request();
        }
    }

    void file_dialog_window::file_dialog_visible_changed()
    {
        if(!get_visible())
        {
            cancel_loading();
            return;
        }

        if(get_closed() || get_disposed())
        {
            return;
        }

        if((entry_generation == 0u) && !current_directory.empty())
        {
            if(directory_history.empty())
            {
                directory_history.push_back(current_directory);
                directory_history_index = 0u;
                refresh_navigation_button();
            }

            loading_status_active = true;
            directory_loading = true;
            entry_generation = loader->request_directory(current_directory);
        }

        if(place_generation == 0u)
        {
            place_generation = loader->request_place_list();
        }
    }

    file_dialog_window::file_dialog_window(const u32string &name, const u32string &title, const u32string &action_text) : dialog_window(name)
    {
        management = make_unique<shell_management>();
        set_title(title);
        set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
        uint64_t entry_left = (CONTENT_MARGIN + PLACE_WIDTH) + PLACE_GAP;
        uint64_t entry_width = (WINDOW_WIDTH - CONTENT_MARGIN) - entry_left;
        uint64_t directory_left = CONTENT_MARGIN + ((UP_WIDTH + NAVIGATION_GAP) * 3u);
        uint64_t directory_width = (((WINDOW_WIDTH - CONTENT_MARGIN) - GO_WIDTH) - DIRECTORY_GAP) - directory_left;
        auto place_label = make_shared<label>(U"label_place");
        place_label->set_text(language_pack::get_current().get_text(U"dialog_quick_access"));
        place_label->set_rect(rectangle_t{CONTENT_MARGIN, (DIRECTORY_TOP + DIRECTORY_HEIGHT) + DIRECTORY_GAP, PLACE_WIDTH, HEADER_HEIGHT});
        get_control_list().add(place_label);
        auto entry_label = make_shared<label>(U"label_entry");
        entry_label->set_text(language_pack::get_current().get_text(U"dialog_file_list"));
        entry_label->set_rect(rectangle_t{entry_left, (DIRECTORY_TOP + DIRECTORY_HEIGHT) + DIRECTORY_GAP, entry_width, HEADER_HEIGHT});
        get_control_list().add(entry_label);
        directory_textbox = make_shared<textbox>(U"textbox_directory");
        directory_textbox->set_rect(rectangle_t{directory_left, DIRECTORY_TOP, directory_width, DIRECTORY_HEIGHT});
        get_control_list().add(directory_textbox);

        directory_textbox->on_focus_out += [this](control_base &, event_args_t &)
        {
            pending_directory.reset();
            pending_directory_generation++;

            for(const auto &[hand, pointer] : get_runtime().pointer_map)
            {
                if((button_go && pointer.capture) && (pointer.capture->control == button_go->get_id()))
                {
                    pending_directory = directory_textbox->get_text();
                    break;
                }
            }
        };

        address_bar = make_shared<file_address_bar>(U"directory_address_bar", directory_textbox);
        address_bar->set_rect(directory_textbox->get_rect());

        address_bar->configure_navigation([this](const u32string &value)
        {
            return set_directory(value);
        });

        get_control_list().add(address_bar);
        button_go = make_shared<button>(U"button_go");
        button_go->set_rect(rectangle_t{(directory_textbox->get_rect().left + directory_textbox->get_rect().width) + DIRECTORY_GAP, DIRECTORY_TOP, GO_WIDTH, DIRECTORY_HEIGHT});
        configure_navigation_button(*button_go, GO_ICON, language_pack::get_current().get_text(U"dialog_go"));
        get_control_list().add(button_go);

        button_go->on_pointer_up += [this](control_base &, pointer_event_args_t &event)
        {
            if(event.cancelled)
            {
                pending_directory.reset();
            }
            else if(pending_directory)
            {
                begin_invoke([this, generation = pending_directory_generation]()
                {
                    if(pending_directory_generation == generation)
                    {
                        pending_directory.reset();
                    }
                });
            }
        };

        button_up = make_shared<button>(U"button_up");
        button_up->set_rect(rectangle_t{CONTENT_MARGIN + ((UP_WIDTH + NAVIGATION_GAP) * 2u), DIRECTORY_TOP, UP_WIDTH, DIRECTORY_HEIGHT});
        configure_navigation_button(*button_up, UP_ICON, language_pack::get_current().get_text(U"dialog_up"));
        get_control_list().add(button_up);
        button_back = make_shared<button>(U"button_back");
        button_back->set_rect(rectangle_t{CONTENT_MARGIN, DIRECTORY_TOP, UP_WIDTH, DIRECTORY_HEIGHT});
        configure_navigation_button(*button_back, BACK_ICON, language_pack::get_current().get_text(U"dialog_back"));
        get_control_list().add(button_back);
        button_forward = make_shared<button>(U"button_forward");
        button_forward->set_rect(rectangle_t{CONTENT_MARGIN + (UP_WIDTH + NAVIGATION_GAP), DIRECTORY_TOP, UP_WIDTH, DIRECTORY_HEIGHT});
        configure_navigation_button(*button_forward, FORWARD_ICON, language_pack::get_current().get_text(U"dialog_forward"));
        get_control_list().add(button_forward);
        place_listview = make_shared<listview>(U"listview_place");
        place_listview->set_rect(rectangle_t{CONTENT_MARGIN, LIST_TOP, PLACE_WIDTH, LIST_HEIGHT});
        place_listview->set_header_height(0u);
        place_listview->set_row_height(ROW_HEIGHT);
        place_listview->get_column_list().assign({make_shared<listview_column>(U"", PLACE_WIDTH - COLUMN_SCROLLBAR_RESERVE)});
        get_control_list().add(place_listview);
        entry_listview = make_shared<listview>(U"listview_entry");
        entry_listview->set_rect(rectangle_t{entry_left, LIST_TOP, entry_width, LIST_HEIGHT});
        static constexpr uint64_t MODIFIED_WIDTH = 196u;
        static constexpr uint64_t TYPE_WIDTH = 156u;
        static constexpr uint64_t SIZE_WIDTH = 108u;
        uint64_t name_width = (((entry_width - COLUMN_SCROLLBAR_RESERVE) - MODIFIED_WIDTH) - TYPE_WIDTH) - SIZE_WIDTH;
        entry_listview->set_row_height(ROW_HEIGHT);
        entry_listview->set_header_height(HEADER_HEIGHT);
        entry_listview->get_column_list().assign({make_shared<listview_column>(language_pack::get_current().get_text(U"dialog_name"), name_width), make_shared<listview_column>(language_pack::get_current().get_text(U"dialog_modified"), MODIFIED_WIDTH), make_shared<listview_column>(language_pack::get_current().get_text(U"dialog_type"), TYPE_WIDTH), make_shared<listview_column>(language_pack::get_current().get_text(U"dialog_size"), SIZE_WIDTH)});
        get_control_list().add(entry_listview);
        auto filename_label = make_shared<label>(U"label_filename");
        filename_label->set_text(language_pack::get_current().get_text(U"dialog_filename"));
        filename_label->set_rect(rectangle_t{CONTENT_MARGIN, FILENAME_TOP, FIELD_LABEL_WIDTH, FILENAME_HEIGHT});
        get_control_list().add(filename_label);
        filename_textbox = make_shared<textbox>(U"textbox_filename");
        uint64_t field_left = CONTENT_MARGIN + FIELD_LABEL_WIDTH;
        uint64_t field_width = (WINDOW_WIDTH - CONTENT_MARGIN) - field_left;
        filename_textbox->set_rect(rectangle_t{field_left, FILENAME_TOP, field_width, FILENAME_HEIGHT});
        get_control_list().add(filename_textbox);
        uint64_t filter_top = (FILENAME_TOP + FILENAME_HEIGHT) + ACTION_GAP;
        auto filter_label = make_shared<label>(U"label_filter");
        filter_label->set_text(language_pack::get_current().get_text(U"dialog_file_type"));
        filter_label->set_rect(rectangle_t{CONTENT_MARGIN, filter_top, FIELD_LABEL_WIDTH, FILENAME_HEIGHT});
        get_control_list().add(filter_label);
        filter_combobox = make_shared<combobox>(U"combobox_file_type");
        filter_combobox->set_rect(rectangle_t{field_left, filter_top, field_width, FILENAME_HEIGHT});
        filter_combobox->set_dropdown_style(easyvrui::combobox_dropdown_style_t::dropdown_list);
        get_control_list().add(filter_combobox);

        filter_combobox->on_selection_changed += [this](control_base &, event_args_t &)
        {
            filter_combobox_selection_changed();
        };

        set_filter_list({file_filter_t{language_pack::get_current().get_text(U"dialog_all_file"), {U"*.*"}}});
        button_confirm = make_shared<button>(U"button_confirm");
        button_confirm->set_rect(rectangle_t{ACTION_LEFT, ACTION_TOP, ACTION_WIDTH, FILENAME_HEIGHT});
        button_confirm->set_text(action_text);
        get_control_list().add(button_confirm);
        button_cancel = make_shared<button>(U"button_cancel");
        button_cancel->set_rect(rectangle_t{(ACTION_LEFT + ACTION_WIDTH) + ACTION_GAP, ACTION_TOP, ACTION_WIDTH, FILENAME_HEIGHT});
        button_cancel->set_text(language_pack::get_current().get_text(U"dialog_cancel"));
        get_control_list().add(button_cancel);

        button_back->on_click += [this](control_base &, event_args_t &)
        {
            button_back_click();
        };

        button_forward->on_click += [this](control_base &, event_args_t &)
        {
            button_forward_click();
        };

        button_go->on_click += [this](control_base &, event_args_t &)
        {
            button_go_click();
        };

        button_up->on_click += [this](control_base &, event_args_t &)
        {
            button_up_click();
        };

        button_confirm->on_click += [this](control_base &, event_args_t &)
        {
            button_confirm_click();
        };

        button_cancel->on_click += [this](control_base &, event_args_t &)
        {
            button_cancel_click();
        };

        entry_listview->on_selection_changed += [this](control_base &, event_args_t &)
        {
            entry_listview_selection_changed();
        };

        entry_listview->on_row_double_click += [this](control_base &, listview_item_event_args_t &)
        {
            entry_listview_double_click();
        };

        place_listview->on_selection_changed += [this](control_base &, event_args_t &)
        {
            place_listview_selection_changed();
        };

        filename_textbox->on_key_down += [this](control_base &, key_event_args_t &event)
        {
            filename_textbox_key_down(event);
        };

        filename_textbox->on_text_changed += [this](control_base &, event_args_t &)
        {
            filename_textbox_text_changed();
        };

        loader = make_unique<shell_file_loader>(get_runtime().get_connection().get_dispatcher(true), [this](const shell_file_batch_t &batch)
        {
            apply_loader_batch(batch);
        });

        visible_subscription = on_visible_changed.add([this](control_base &, event_args_t &)
        {
            file_dialog_visible_changed();
        });

        shown_subscription = on_shown.add([this](control_base &, event_args_t &)
        {
            const auto &filename = filename_textbox->get_text();
            size_t end = filename.size();
            size_t suffix = filename.rfind(U'.');

            if(((suffix != u32string::npos) && (suffix != 0u)) && (filename.find_first_of(U"\\/:\"") == u32string::npos))
            {
                end = suffix;
            }

            filename_textbox->select(0u, static_cast<uint64_t>(end));
            filename_textbox->focus();
        });

        closed_subscription = on_closed.add([this](control_base &, event_args_t &)
        {
            cancel_loading();
        });

        disposed_subscription = on_disposed.add([this](control_base &, event_args_t &)
        {
            cancel_loading();
        });

        error_code error;
        auto directory = filesystem::current_path(error);

        if(!error)
        {
            current_directory = directory.lexically_normal();
            address_bar->set_directory(current_directory);
        }

        refresh_navigation_button();
    }

    file_dialog_window::~file_dialog_window()
    {
        cancel_loading();
        loader.reset();
        on_visible_changed.remove(visible_subscription);
        on_shown.remove(shown_subscription);
        on_closed.remove(closed_subscription);
        on_disposed.remove(disposed_subscription);
        filter_combobox->on_selection_changed.clear();
        filename_textbox->on_text_changed.clear();
        filename_textbox->on_key_down.clear();
        directory_textbox->on_focus_out.clear();
        button_back->on_click.clear();
        button_forward->on_click.clear();
        button_go->on_click.clear();
        button_go->on_pointer_up.clear();
        button_up->on_click.clear();
        button_confirm->on_click.clear();
        button_cancel->on_click.clear();
        place_listview->on_selection_changed.clear();
        entry_listview->on_selection_changed.clear();
        entry_listview->on_row_double_click.clear();
    }

    void file_dialog_window::filename_textbox_key_down(key_event_args_t &event)
    {
        auto key = event.key;

        if(key == U"Escape")
        {
            button_cancel_click();
        }
        else if(parse_keyboard_key(key) == keyboard_key_t::enter)
        {
            button_confirm_click();
        }
    }

    void file_dialog_window::filename_textbox_text_changed()
    {
        reset_file_choice();
    }

    void file_dialog_window::reset_file_choice()
    {
    }

    void file_dialog_window::show_dialog_error(const u32string &value)
    {
        loading_status_active = false;
        show_messagebox(value, get_title(), messagebox_icon_t::error, *this);
    }

    u32string file_dialog_window::get_directory() const
    {
        return convert_wstr_to_u32str(current_directory.wstring());
    }

    bool file_dialog_window::set_directory(const u32string &value)
    {
        if(value.find(U'\0') != u32string::npos)
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_invalid_directory"));
            return false;
        }

        reset_file_choice();
        filesystem::path directory;

        try
        {
            directory = filesystem::path(convert_u32str_to_wstr(value));

            if(directory.is_relative() && !shell_management::is_server_root(directory))
            {
                directory = current_directory / directory;
            }

            directory = shell_management::is_server_root(directory) ? directory.root_name().make_preferred() : directory.lexically_normal();
        }
        catch(const exception &)
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_invalid_directory"));
            return false;
        }

        error_code error;

        if(!shell_management::is_server_root(directory) && (!filesystem::is_directory(directory, error) || error))
        {
            show_dialog_error(language_pack::get_current().get_text(U"dialog_directory_unavailable"));
            return false;
        }

        return refresh_entry_list(directory);
    }

    void file_dialog_window::set_navigation_callback(const std::function<void(const filesystem::path &)> &directory, const std::function<void(size_t)> &filter)
    {
        directory_changed = directory;
        filter_index_changed = filter;
    }

    void file_dialog_window::notify_navigation_state() const
    {
        if(directory_changed)
        {
            directory_changed(current_directory);
        }

        if(filter_index_changed)
        {
            filter_index_changed(filter_index);
        }
    }

    const u32string &file_dialog_window::get_filename() const
    {
        return filename_textbox->get_text();
    }

    void file_dialog_window::set_filename(const u32string &value)
    {
        filename_textbox->set_text(value);
    }

    void file_dialog_window::set_confirm_text(const u32string &value)
    {
        button_confirm->set_text(value);
    }

    const u32string &file_dialog_window::get_selected_path() const
    {
        return selected_path;
    }

    bool file_dialog_window::get_loading() const
    {
        return directory_loading;
    }

    filesystem::path file_dialog_window::prepare_file_path(const filesystem::path &value) const
    {
        return value;
    }

    bool file_dialog_window::is_filter_match(const filesystem::path &value) const
    {
        if(filter_list.empty())
        {
            return true;
        }

        for(const auto &pattern : filter_list[filter_index].pattern_list)
        {
            if(management->is_filename_match(value, pattern))
            {
                return true;
            }
        }

        return false;
    }

    void file_dialog_window::reload_filter()
    {
        reset_file_choice();

        if((loader && !current_directory.empty()) && get_visible())
        {
            u32string filename = get_filename();
            refresh_entry_list(current_directory);
            set_filename(filename);
        }
    }

    void file_dialog_window::filter_combobox_selection_changed()
    {
        if(synchronizing_filter)
        {
            return;
        }

        int64_t index = filter_combobox->get_selected_index();

        if((index >= 0) && (static_cast<size_t>(index) < filter_list.size()))
        {
            set_filter_index(static_cast<size_t>(index));
        }
    }

    const vector<file_filter_t> &file_dialog_window::get_filter_list() const
    {
        return filter_list;
    }

    void file_dialog_window::set_filter_list(const vector<file_filter_t> &value)
    {
        REQUIRE(!value.empty(), error_key_t::candidate_string_sequence);
        vector<u32string> text_list;

        for(const auto &item : value)
        {
            REQUIRE(!item.name.empty() && !item.pattern_list.empty(), error_key_t::candidate_string_sequence);
            u32string text = item.name + U" (";

            for(size_t index = 0u;index < item.pattern_list.size();index++)
            {
                const auto &pattern = item.pattern_list[index];
                REQUIRE(!pattern.empty() && (pattern.find_first_of(U"/\\:") == u32string::npos), error_key_t::candidate_string_sequence);

                if(index > 0u)
                {
                    text += U"; ";
                }

                text += pattern;
            }

            text_list.push_back(text + U")");
        }

        filter_list = value;
        filter_index = 0u;
        synchronizing_filter = true;
        filter_combobox->get_item_list().assign(text_list);
        filter_combobox->set_selected_index(0);
        synchronizing_filter = false;
        reload_filter();
    }

    size_t file_dialog_window::get_filter_index() const
    {
        return filter_index;
    }

    void file_dialog_window::set_filter_index(size_t value)
    {
        REQUIRE(value < filter_list.size(), error_key_t::selected_item_index_out_of_range);

        if(filter_index == value)
        {
            return;
        }

        filter_index = value;

        if(filter_index_changed)
        {
            filter_index_changed(filter_index);
        }

        synchronizing_filter = true;
        filter_combobox->set_selected_index(static_cast<int64_t>(value));
        synchronizing_filter = false;
        reload_filter();
    }

    void file_dialog_window::refresh_navigation_button()
    {
        button_back->set_enabled(!directory_history.empty() && (directory_history_index > 0u));
        button_forward->set_enabled(!directory_history.empty() && ((directory_history_index + 1u) < directory_history.size()));
        auto parent_directory = current_directory.parent_path();
        button_up->set_enabled(!parent_directory.empty() && (parent_directory != current_directory));
    }

    void file_dialog_window::navigate_history(size_t index)
    {
        if(index >= directory_history.size())
        {
            return;
        }

        size_t previous = directory_history_index;
        u32string path = convert_wstr_to_u32str(directory_history[index].wstring());
        directory_history_index = index;

        if(!set_directory(path))
        {
            directory_history_index = previous;
        }

        refresh_navigation_button();
    }

    void file_dialog_window::button_back_click()
    {
        if(directory_history_index > 0u)
        {
            navigate_history(directory_history_index - 1u);
        }
    }

    void file_dialog_window::button_forward_click()
    {
        if(!directory_history.empty() && ((directory_history_index + 1u) < directory_history.size()))
        {
            navigate_history(directory_history_index + 1u);
        }
    }

    void file_dialog_window::configure_navigation_button(button &item, const u32string &glyph, const u32string &text)
    {
        font_t face;
        face.family = NAVIGATION_FONT;
        face.size = NAVIGATION_ICON_SIZE;
        item.set_font(face);
        item.set_text(glyph);
        item.set_tooltip_text(text);
    }
}