#include "file_dialog_window.h"
#include "internal/control_access.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "control/button.h"
#include "control/combobox.h"
#include "control/control_collection.h"
#include "control/label.h"
#include "control/listview.h"
#include "control/textbox.h"
#include "control/tooltip.h"
#include "common/value.h"
#include "driver/shell/shell_catalog.h"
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
        set_directory(directory_textbox->get_text());
    }

    filesystem::path file_dialog_window::get_file_path_from_text() const
    {
        filesystem::path value(convert_u32str_to_wstr(filename_textbox->get_text()));

        if(!catalog->is_file_path_valid(value))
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
        const auto &row_list = entry_listview->get_row_list();

        if((row < int64_t{0}) || (static_cast<size_t>(row) >= row_list.size()))
        {
            return {};
        }

        uint64_t id = row_list[static_cast<size_t>(row)].id;

        if((id == 0u) || ((id - uint64_t{1u}) >= static_cast<uint64_t>(entry_display_index_list.size())))
        {
            return {};
        }

        size_t index = entry_display_index_list[static_cast<size_t>(id - uint64_t{1u})];
        return (index < entry_path_list.size()) ? entry_path_list[index] : filesystem::path{};
    }

    vector<filesystem::path> file_dialog_window::get_selected_file_list() const
    {
        set<uint64_t> row_set;

        for(const auto &cell : entry_listview->get_selected_cell_list())
        {
            row_set.insert(cell.row);
        }

        vector<filesystem::path> result;

        for(uint64_t row : row_set)
        {
            if(row > static_cast<uint64_t>(numeric_limits<int64_t>::max()))
            {
                continue;
            }

            auto value = get_entry_path(static_cast<int64_t>(row));

            if(!value.empty())
            {
                result.push_back(value);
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
            set_status_text(language_pack::get_current().get_text(U"dialog_select_filename"));
            return;
        }

        filesystem::path value;

        try
        {
            value = prepare_file_path(get_file_path_from_text());
        }
        catch(const exception &)
        {
            set_status_text(language_pack::get_current().get_text(U"dialog_invalid_filename"));
            return;
        }

        if(value.empty())
        {
            reset_file_choice();
            set_status_text(language_pack::get_current().get_text(U"dialog_invalid_filename"));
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
            set_status_text(language_pack::get_current().get_text(U"dialog_invalid_filename"));
            return;
        }

        auto parent_directory = value.parent_path();

        if(!filesystem::is_directory(parent_directory, error) || error)
        {
            set_status_text(language_pack::get_current().get_text(U"dialog_parent_unavailable"));
            return;
        }

        if(!accept_file_path(value))
        {
            return;
        }

        selected_path = convert_wstr_to_u32str(value.wstring());

        if(!close(convert_u32str_to_str(selected_path)))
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
            set_status_text(language_pack::get_current().get_text(U"dialog_entry_unavailable"));
        }
        else
        {
            filename_textbox->set_text(directory ? u32string{} : convert_wstr_to_u32str(value.filename().wstring()));
            reset_file_choice();
            set_status_text(U"");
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
            set_status_text(language_pack::get_current().get_text(U"dialog_entry_unavailable"));
        }
        else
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
        entry_row_cache = make_shared<vector<listview_row_t>>();
        entry_listview->set_row_list({});
        control_access::set_scroll_offset(*(entry_listview), 0u);
        control_access::set_horizontal_scroll_offset(*(entry_listview), 0u);
        current_directory = directory;

        if(directory_changed && !current_directory.empty())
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
        directory_textbox->set_text(convert_wstr_to_u32str(current_directory.wstring()));
        filename_textbox->set_text(U"");
        loading_status_active = true;
        directory_loading = true;
        status_label->set_text(U"");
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
                set_status_text(language_pack::get_current().get_text(U"dialog_read_directory_failed"));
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
        auto cache = place ? place_row_cache : entry_row_cache;
        auto &path_list = place ? place_path_list : entry_path_list;
        bool base = (batch.type == shell_file_batch_type_t::entry_base) || (batch.type == shell_file_batch_type_t::place_base);

        if(base)
        {
            item.clear_selection();

            if(!is_current())
            {
                return;
            }

            cache = make_shared<vector<listview_row_t>>();
            (place ? place_row_cache : entry_row_cache) = cache;
            cache->reserve(batch.entry_list->size());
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

                    entry_display_index_list[entry.index] = cache->size();
                }

                listview_row_t row;
                row.id = static_cast<uint64_t>(entry.index) + 1u;
                row.cell_list.push_back(convert_wstr_to_u32str(entry.path.filename().empty() ? entry.path.wstring() : entry.path.filename().wstring()));

                if(!place)
                {
                    row.cell_list.push_back(U"");
                    row.cell_list.push_back(language_pack::get_current().get_text(entry.directory ? U"dialog_folder" : U"dialog_file"));
                    row.cell_list.push_back(U"");
                }

                cache->push_back(move(row));
                path_list.push_back(entry.path);
            }

            item.set_row_list(*cache);

            if(!is_current())
            {
                return;
            }

            item.set_data_provider(static_cast<uint64_t>(cache->size()), [model = cache](uint64_t row, uint64_t column) -> grid_value_t
            {
                const auto &cell_list = (*model)[static_cast<size_t>(row)].cell_list;
                return (column < static_cast<uint64_t>(cell_list.size())) ? cell_list[static_cast<size_t>(column)] : u32string{};
            });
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

                if(((display_index >= cache->size()) || (display_index >= path_list.size())) || (path_list[display_index] != entry.path))
                {
                    continue;
                }

                auto &row = (*cache)[display_index];
                row.icon = entry.information.icon;

                if(!entry.information.display_name.empty())
                {
                    row.cell_list[0u] = convert_wstr_to_u32str(entry.information.display_name);
                }

                if(!place)
                {
                    row.cell_list[1u] = convert_wstr_to_u32str(entry.modified_text);

                    if(!entry.information.type_name.empty())
                    {
                        row.cell_list[2u] = convert_wstr_to_u32str(entry.information.type_name);
                    }

                    row.cell_list[3u] = convert_wstr_to_u32str(entry.size_text);
                }
            }

            if(batch.complete)
            {
                item.set_row_list(*cache);
            }
            else
            {
                item.refresh_data();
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

        if((!place && batch.complete) && loading_status_active)
        {
            set_status_text(batch.skipped ? language_pack::get_current().get_text(U"dialog_some_entry_unavailable") : u32string{});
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
            loading_status_active = get_status_text().empty();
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
        catalog = make_unique<shell_catalog>();
        entry_row_cache = make_shared<vector<listview_row_t>>();
        place_row_cache = make_shared<vector<listview_row_t>>();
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
        button_go = make_shared<button>(U"button_go");
        button_go->set_rect(rectangle_t{(directory_textbox->get_rect().left + directory_textbox->get_rect().width) + DIRECTORY_GAP, DIRECTORY_TOP, GO_WIDTH, DIRECTORY_HEIGHT});
        configure_navigation_button(*button_go, GO_ICON, language_pack::get_current().get_text(U"dialog_go"));
        get_control_list().add(button_go);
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
        place_listview->set_column_list({listview_column_t{U"", PLACE_WIDTH - COLUMN_SCROLLBAR_RESERVE}});

        place_listview->set_cell_renderer([this](render_context &context, const grid_cell_render_t &cell)
        {
            render_list_cell(context, cell, *place_listview);
        });

        get_control_list().add(place_listview);
        entry_listview = make_shared<listview>(U"listview_entry");
        entry_listview->set_rect(rectangle_t{entry_left, LIST_TOP, entry_width, LIST_HEIGHT});
        static constexpr uint64_t MODIFIED_WIDTH = 196u;
        static constexpr uint64_t TYPE_WIDTH = 156u;
        static constexpr uint64_t SIZE_WIDTH = 108u;
        uint64_t name_width = (((entry_width - COLUMN_SCROLLBAR_RESERVE) - MODIFIED_WIDTH) - TYPE_WIDTH) - SIZE_WIDTH;
        entry_listview->set_row_height(ROW_HEIGHT);
        entry_listview->set_header_height(HEADER_HEIGHT);
        entry_listview->set_column_list({listview_column_t{language_pack::get_current().get_text(U"dialog_name"), name_width}, listview_column_t{language_pack::get_current().get_text(U"dialog_modified"), MODIFIED_WIDTH}, listview_column_t{language_pack::get_current().get_text(U"dialog_type"), TYPE_WIDTH}, listview_column_t{language_pack::get_current().get_text(U"dialog_size"), SIZE_WIDTH}});

        entry_listview->set_cell_renderer([this](render_context &context, const grid_cell_render_t &cell)
        {
            render_list_cell(context, cell, *entry_listview);
        });

        get_control_list().add(entry_listview);
        auto filename_label = make_shared<label>(U"label_filename");
        filename_label->set_text(language_pack::get_current().get_text(U"dialog_filename"));
        filename_label->set_rect(rectangle_t{CONTENT_MARGIN, FILENAME_TOP, FIELD_LABEL_WIDTH, FILENAME_HEIGHT});
        get_control_list().add(filename_label);
        filename_textbox = make_shared<textbox>(U"textbox_filename");
        uint64_t field_left = CONTENT_MARGIN + FIELD_LABEL_WIDTH;
        uint64_t action_left = (WINDOW_WIDTH - CONTENT_MARGIN) - CONFIRM_WIDTH;
        uint64_t field_width = (action_left - ACTION_GAP) - field_left;
        filename_textbox->set_rect(rectangle_t{field_left, FILENAME_TOP, field_width, FILENAME_HEIGHT});
        get_control_list().add(filename_textbox);
        uint64_t filter_top = (FILENAME_TOP + FILENAME_HEIGHT) + ACTION_GAP;
        auto filter_label = make_shared<label>(U"label_filter");
        filter_label->set_text(language_pack::get_current().get_text(U"dialog_file_type"));
        filter_label->set_rect(rectangle_t{CONTENT_MARGIN, filter_top, FIELD_LABEL_WIDTH, FILENAME_HEIGHT});
        get_control_list().add(filter_label);
        filter_combobox = make_shared<combobox>(U"combobox_file_type");
        filter_combobox->set_rect(rectangle_t{field_left, filter_top, field_width, FILENAME_HEIGHT});
        filter_combobox->set_editable(false);
        get_control_list().add(filter_combobox);

        filter_combobox->on_selection_changed += [this](control_base &, event_data_t &)
        {
            filter_combobox_selection_changed();
        };

        set_filter_list({file_filter_t{language_pack::get_current().get_text(U"dialog_all_file"), {U"*.*"}}});
        button_confirm = make_shared<button>(U"button_confirm");
        button_confirm->set_rect(rectangle_t{action_left, FILENAME_TOP, CONFIRM_WIDTH, FILENAME_HEIGHT});
        button_confirm->set_text(action_text);
        get_control_list().add(button_confirm);
        button_cancel = make_shared<button>(U"button_cancel");
        button_cancel->set_rect(rectangle_t{action_left, filter_top, CANCEL_WIDTH, FILENAME_HEIGHT});
        button_cancel->set_text(language_pack::get_current().get_text(U"dialog_cancel"));
        get_control_list().add(button_cancel);
        status_label = make_shared<label>(U"label_status");
        status_label->set_rect(rectangle_t{CONTENT_MARGIN, STATUS_TOP, WINDOW_WIDTH - (CONTENT_MARGIN * 2u), STATUS_HEIGHT});
        status_label->set_visible(false);
        get_control_list().add(status_label);

        button_back->on_click += [this](control_base &, event_data_t &)
        {
            button_back_click();
        };

        button_forward->on_click += [this](control_base &, event_data_t &)
        {
            button_forward_click();
        };

        button_go->on_click += [this](control_base &, event_data_t &)
        {
            button_go_click();
        };

        button_up->on_click += [this](control_base &, event_data_t &)
        {
            button_up_click();
        };

        button_confirm->on_click += [this](control_base &, event_data_t &)
        {
            button_confirm_click();
        };

        button_cancel->on_click += [this](control_base &, event_data_t &)
        {
            button_cancel_click();
        };

        entry_listview->on_selection_changed += [this](control_base &, event_data_t &)
        {
            entry_listview_selection_changed();
        };

        entry_listview->on_row_double_click += [this](control_base &, event_data_t &)
        {
            entry_listview_double_click();
        };

        place_listview->on_selection_changed += [this](control_base &, event_data_t &)
        {
            place_listview_selection_changed();
        };

        directory_textbox->on_key_down += [this](control_base &, event_data_t &event)
        {
            textbox_key_down(event, true);
        };

        filename_textbox->on_key_down += [this](control_base &, event_data_t &event)
        {
            textbox_key_down(event, false);
        };

        filename_textbox->on_text_changed += [this](control_base &, event_data_t &)
        {
            filename_textbox_text_changed();
        };

        loader = make_unique<shell_file_loader>(get_runtime().get_connection().get_dispatcher(), [this](const shell_file_batch_t &batch)
        {
            apply_loader_batch(batch);
        });

        visible_subscription = on_visible_changed.add([this](control_base &, event_data_t &)
        {
            file_dialog_visible_changed();
        });

        closed_subscription = on_closed.add([this](control_base &, event_data_t &)
        {
            cancel_loading();
        });

        disposed_subscription = on_disposed.add([this](control_base &, event_data_t &)
        {
            cancel_loading();
        });

        error_code error;
        auto directory = filesystem::current_path(error);

        if(!error)
        {
            current_directory = directory.lexically_normal();
            directory_textbox->set_text(convert_wstr_to_u32str(current_directory.wstring()));
        }

        refresh_navigation_button();
    }

    file_dialog_window::~file_dialog_window()
    {
        cancel_loading();
        loader.reset();
        on_visible_changed.remove(visible_subscription);
        on_closed.remove(closed_subscription);
        on_disposed.remove(disposed_subscription);
        place_listview->set_cell_renderer({});
        entry_listview->set_cell_renderer({});
        filter_combobox->on_selection_changed.clear();
        filename_textbox->on_text_changed.clear();
        filename_textbox->on_key_down.clear();
        directory_textbox->on_key_down.clear();
        button_back->on_click.clear();
        button_forward->on_click.clear();
        button_go->on_click.clear();
        button_up->on_click.clear();
        button_confirm->on_click.clear();
        button_cancel->on_click.clear();
        place_listview->on_selection_changed.clear();
        entry_listview->on_selection_changed.clear();
        entry_listview->on_row_double_click.clear();
    }

    void file_dialog_window::render_list_cell(render_context &context, const grid_cell_render_t &cell, const listview &item) const
    {
        static constexpr double ICON_SIZE = 24.0;
        static constexpr double ICON_GAP = 8.0;
        auto rectangle = context.get_inset_rectangle(cell.rectangle, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
        const auto &row_cache = (&item == place_listview.get()) ? (*place_row_cache) : (*entry_row_cache);

        if((cell.cell.column == 0u) && (cell.cell.row < static_cast<uint64_t>(row_cache.size())))
        {
            auto row_icon = row_cache[static_cast<size_t>(cell.cell.row)].icon;
            double size = min(ICON_SIZE, min(rectangle.width, rectangle.height));

            if(row_icon && (size > 0.0))
            {
                context.draw_image(*row_icon, {rectangle.left, rectangle.top + ((rectangle.height - size) * 0.5), size, size});
            }

            double inset = min(rectangle.width, ICON_SIZE + ICON_GAP);
            rectangle.left += inset;
            rectangle.width -= inset;
        }

        u32string text = grid::get_value_text(cell.value);

        if(context.measure(text, item.get_font()) > rectangle.width)
        {
            static const u32string ELLIPSIS = U"\u2026";
            size_t first = 0u;
            size_t last = text.size();

            while(first < last)
            {
                size_t middle = first + (((last - first) + size_t{1u}) / size_t{2u});

                if(context.measure(text.substr(0u, middle) + ELLIPSIS, item.get_font()) <= rectangle.width)
                {
                    first = middle;
                }
                else
                {
                    last = middle - size_t{1u};
                }
            }

            text = (context.measure(ELLIPSIS, item.get_font()) <= rectangle.width) ? (text.substr(0u, first) + ELLIPSIS) : u32string{};
        }

        if(cell.cell.column == 3u)
        {
            double width = min(rectangle.width, context.measure(text, item.get_font()));
            rectangle.left += rectangle.width - width;
            rectangle.width = width;
        }

        context.draw_text(text, item.get_font(), rectangle, context.get_foreground(item));
    }

    void file_dialog_window::textbox_key_down(event_data_t &event, bool directory)
    {
        if(event.name != U"key_down")
        {
            return;
        }

        auto key = event.data.get_property<u32string>(U"key");

        if(key == U"Escape")
        {
            button_cancel_click();
        }
        else if(key == U"Enter")
        {
            if(directory)
            {
                button_go_click();
            }
            else
            {
                button_confirm_click();
            }
        }
    }

    void file_dialog_window::filename_textbox_text_changed()
    {
        reset_file_choice();
        set_status_text(U"");
    }

    void file_dialog_window::reset_file_choice()
    {
    }

    void file_dialog_window::set_status_text(const u32string &value)
    {
        loading_status_active = value.empty() && directory_loading;
        status_label->set_text(value);
        status_label->set_visible(!value.empty());
    }

    u32string file_dialog_window::get_directory() const
    {
        return convert_wstr_to_u32str(current_directory.wstring());
    }

    bool file_dialog_window::set_directory(const u32string &value)
    {
        if(value.find(U'\0') != u32string::npos)
        {
            set_status_text(language_pack::get_current().get_text(U"dialog_invalid_directory"));
            return false;
        }

        reset_file_choice();
        filesystem::path directory;

        try
        {
            directory = filesystem::path(convert_u32str_to_wstr(value));

            if(directory.is_relative())
            {
                directory = current_directory / directory;
            }

            directory = directory.lexically_normal();
        }
        catch(const exception &)
        {
            set_status_text(language_pack::get_current().get_text(U"dialog_invalid_directory"));
            return false;
        }

        error_code error;

        if(!filesystem::is_directory(directory, error) || error)
        {
            set_status_text(language_pack::get_current().get_text(U"dialog_directory_unavailable"));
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

    const u32string &file_dialog_window::get_status_text() const
    {
        return status_label->get_text();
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
            if(catalog->is_filename_match(value, pattern))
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
        filter_combobox->set_item_list(text_list);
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
        button_up->set_enabled(!current_directory.empty() && (current_directory.parent_path() != current_directory));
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
        auto tip = make_shared<tooltip>(U"tooltip_" + item.get_name());
        tip->set_target(&item);
        tip->set_text(text);
        get_control_list().add(tip);
    }
}