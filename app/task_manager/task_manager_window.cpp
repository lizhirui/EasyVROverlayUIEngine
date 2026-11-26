#include "task_manager_window.h"
#include "application_support.h"
#include "driver/system_memory.h"
#include <easyvrui.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <iomanip>
#include <limits>
#include <memory>
#include <numeric>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

class task_manager_window::listview_access : public listview
{
    public:
        static uint64_t get_offset(const listview &view)
        {
            auto read = &listview_access::get_scroll_offset;
            return (view.*read)();
        }

        static void restore_offset(listview &view, uint64_t offset)
        {
            auto write = &listview_access::set_scroll_offset;
            (view.*write)(offset);
        }
};

void task_manager_window::localize_column_text(listview &item, const vector<u32string> &text_key_list)
{
    auto &column = item.get_column_list();
    size_t count = min(column.get_size(), text_key_list.size());

    for(size_t index = 0u;index < count;index++)
    {
        column[index]->set_text(language.get_text(text_key_list[index]));
    }
}

u32string task_manager_window::format_memory(uint64_t byte_count)
{
    ostringstream output;
    ((output << fixed) << setprecision(1)) << (static_cast<double>(byte_count) / MEBIBYTE_BYTE_COUNT);
    return task_manager_support::convert_str_to_u32str(output.str()) + U" MB";
}

int32_t task_manager_window::compare_application(const application_snapshot_t &left, const application_snapshot_t &right, size_t column_index)
{
    auto compare_value = [](const auto &first, const auto &second) -> int32_t
    {
        if(first < second)
        {
            return -1;
        }

        if(second < first)
        {
            return 1;
        }

        return 0;
    };

    auto finite_value = [](double value)
    {
        return isfinite(value) ? value : -numeric_limits<double>::infinity();
    };

    int32_t result = 0;

    switch(column_index)
    {
        case COLUMN_APPLICATION:
        {
            result = compare_value(left.name, right.name);
            break;
        }

        case COLUMN_CPU:
        {
            result = compare_value(finite_value(left.cpu_percent), finite_value(right.cpu_percent));
            break;
        }

        case COLUMN_MEMORY:
        {
            result = compare_value(left.memory_bytes, right.memory_bytes);
            break;
        }

        case COLUMN_GPU:
        {
            result = compare_value(finite_value(left.gpu_percent), finite_value(right.gpu_percent));
            break;
        }

        case COLUMN_SESSION:
        {
            result = compare_value(left.session_id, right.session_id);
            break;
        }

        case COLUMN_PID:
        {
            result = compare_value(left.process_id, right.process_id);
            break;
        }

        case COLUMN_WINDOW_COUNT:
        {
            result = compare_value(left.window_list.size(), right.window_list.size());
            break;
        }

        default:
        {
            break;
        }
    }

    return (result == 0) ? compare_value(left.session_id, right.session_id) : result;
}

void task_manager_window::update_item_list(listview &view, vector<pair<u32string, vector<u32string>>> value)
{
    auto &collection = view.get_item_list();
    unordered_map<u32string, shared_ptr<listview_item>> existing;
    existing.reserve(collection.get_size());

    for(size_t index = 0u;index < collection.get_size();index++)
    {
        auto item = collection[index];
        existing.emplace(item->get_tag(), item);
    }

    vector<shared_ptr<listview_item>> item_list;
    item_list.reserve(value.size());

    for(auto &[key, text] : value)
    {
        auto found = existing.find(key);

        if(found != existing.end())
        {
            found->second->get_cell_list().assign(move(text));
            item_list.push_back(found->second);
        }
        else
        {
            item_list.push_back(make_shared<listview_item>(move(text), nullptr, move(key)));
        }
    }

    collection.assign(move(item_list));
}

u32string task_manager_window::format_percent(double value) const
{
    if(!isfinite(value))
    {
        return language.get_text(U"unavailable");
    }

    ostringstream output;
    (((output << fixed) << setprecision(1)) << value) << '%';
    return task_manager_support::convert_str_to_u32str(output.str());
}

u32string task_manager_window::format_memory_percent(uint64_t byte_count) const
{
    if(total_physical_memory_bytes == 0u)
    {
        return language.get_text(U"unavailable");
    }

    double fraction = static_cast<double>(byte_count) / static_cast<double>(total_physical_memory_bytes);
    return format_percent(fraction * PERCENT_SCALE);
}

const application_snapshot_t *task_manager_window::get_selected_application() const
{
    if(!selected_detail_session_id)
    {
        return nullptr;
    }

    auto iterator = find_if(snapshot_list.begin(), snapshot_list.end(), [this](const application_snapshot_t &item)
    {
        return item.session_id == (*selected_detail_session_id);
    });

    return (iterator == snapshot_list.end()) ? nullptr : &(*iterator);
}

void task_manager_window::update_window_list()
{
    vector<window_entry_t> next_entry_list;
    vector<pair<u32string, vector<u32string>>> row_list;

    for(const application_snapshot_t &application : snapshot_list)
    {
        for(const application_window_t &entry : application.window_list)
        {
            u32string window_name = entry.title;
            u32string application_name = application.name.empty() ? language.get_text(U"application") : application.name;
            u32string process_id = task_manager_support::convert_str_to_u32str(to_string(application.process_id));
            u32string session_id = task_manager_support::convert_str_to_u32str(to_string(application.session_id));
            u32string visibility = entry.visible ? language.get_text(U"visible") : language.get_text(U"hidden");
            row_list.emplace_back(task_manager_support::convert_str_to_u32str(to_string(entry.id)), vector<u32string>{move(window_name), move(application_name), move(process_id), move(session_id), move(visibility)});
            next_entry_list.push_back(window_entry_t{application.session_id, entry.id});
        }
    }

    window_entry_list = move(next_entry_list);
    int64_t selected_index = NO_SELECTION_INDEX;

    if(selected_window)
    {
        for(size_t index = 0u;index < window_entry_list.size();index++)
        {
            const window_entry_t &item = window_entry_list[index];

            if((item.session_id == selected_window->session_id) && (item.window_id == selected_window->window_id))
            {
                selected_index = static_cast<int64_t>(index);
                break;
            }
        }
    }

    if((selected_index == NO_SELECTION_INDEX) && selected_window)
    {
        selected_window.reset();
    }

    updating_window_list = true;
    update_item_list(*listview_window, move(row_list));

    if(listview_window->get_selected_index() != selected_index)
    {
        listview_window->set_selected_index(selected_index);
    }

    updating_window_list = false;
    u32string hint = window_entry_list.empty() ? language.get_text(U"window_empty") : language.get_text(U"select_window");

    if(label_window_hint->get_text() != hint)
    {
        label_window_hint->set_text(hint);
        label_window_hint->set_visible(window_entry_list.empty());
    }

    update_end_button();
}

void task_manager_window::update_detail_list()
{
    vector<size_t> order_list(snapshot_list.size());
    iota(order_list.begin(), order_list.end(), 0u);

    sort(order_list.begin(), order_list.end(), [this](size_t left, size_t right)
    {
        int32_t result = compare_application(snapshot_list[left], snapshot_list[right], sort_column_index);
        return sort_ascending ? (result < 0) : (result > 0);
    });

    vector<pair<u32string, vector<u32string>>> row_list;
    row_list.reserve(order_list.size());
    int64_t selected_index = NO_SELECTION_INDEX;

    for(size_t index = 0u;index < order_list.size();index++)
    {
        const application_snapshot_t &item = snapshot_list[order_list[index]];
        u32string name = item.name.empty() ? language.get_text(U"application") : item.name;
        u32string memory = ((format_memory(item.memory_bytes) + U" (") + format_memory_percent(item.memory_bytes)) + U")";
        row_list.emplace_back(task_manager_support::convert_str_to_u32str(to_string(item.session_id)), vector<u32string>{move(name), format_percent(item.cpu_percent), move(memory), format_percent(item.gpu_percent), task_manager_support::convert_str_to_u32str(to_string(item.session_id)), task_manager_support::convert_str_to_u32str(to_string(item.process_id)), task_manager_support::convert_str_to_u32str(to_string(item.window_list.size()))});

        if(selected_detail_session_id && (item.session_id == (*selected_detail_session_id)))
        {
            selected_index = static_cast<int64_t>(index);
        }
    }

    if((selected_index == NO_SELECTION_INDEX) && selected_detail_session_id)
    {
        selected_detail_session_id.reset();
    }

    updating_detail_list = true;
    update_item_list(*listview_detail, move(row_list));

    if(listview_detail->get_selected_index() != selected_index)
    {
        listview_detail->set_selected_index(selected_index);
    }

    updating_detail_list = false;
    update_end_button();
}

void task_manager_window::update_end_button()
{
    if(is_gpu_page_selected())
    {
        auto process = get_gpu_process();
        button_end->set_text(language.get_text(U"gpu_end_process"));
        button_end->set_enabled(((((process != nullptr) && (process->creation_time != 0u)) && !confirmation_open) && !confirmation_pending) && (!snapshot_request || !snapshot_request->action));
        return;
    }

    bool detail_page_selected = tabcontrol_page->get_selected_index() == DETAIL_PAGE_INDEX;
    u32string label = language.get_text(detail_page_selected ? U"end_application" : U"close_window");

    if(button_end->get_text() != label)
    {
        button_end->set_text(label);
    }

    button_end->set_enabled((((detail_page_selected ? (get_selected_application() != nullptr) : selected_window.has_value()) && !confirmation_pending) && (!snapshot_request || !snapshot_request->action)) && !confirmation_open);
}

void task_manager_window::cancel_confirmation()
{
    confirmation_pending = false;
    confirmation_session_id.reset();
    confirmation_window.reset();
    update_end_button();
}

void task_manager_window::tabcontrol_page_selection_changed(event_args_t &)
{
    gpu_sampler.set_active(get_visible() && is_gpu_page_selected());
    update_end_button();
}

void task_manager_window::listview_window_selection_changed(event_args_t &)
{
    if(updating_window_list)
    {
        return;
    }

    int64_t index = listview_window->get_selected_index();

    if((index < 0) || (static_cast<size_t>(index) >= window_entry_list.size()))
    {
        selected_window.reset();
    }
    else
    {
        selected_window = window_entry_list[static_cast<size_t>(index)];
    }

    update_end_button();
}

void task_manager_window::listview_window_row_double_click(listview_item_event_args_t &event)
{
    int64_t index = listview_window->get_selected_index();

    if(event.item)
    {
        index = static_cast<int64_t>(event.index);
    }

    if((index < 0) || (static_cast<size_t>(index) >= window_entry_list.size()))
    {
        return;
    }

    selected_window = window_entry_list[static_cast<size_t>(index)];
    selected_detail_session_id = selected_window->session_id;
    update_detail_list();
    tabcontrol_page->set_selected_index(DETAIL_PAGE_INDEX);
}

void task_manager_window::listview_detail_selection_changed(event_args_t &)
{
    if(updating_detail_list)
    {
        return;
    }

    int64_t index = listview_detail->get_selected_index();

    if((index < 0) || (static_cast<size_t>(index) >= listview_detail->get_item_list().get_size()))
    {
        selected_detail_session_id.reset();
    }
    else
    {
        selected_detail_session_id = stoull(task_manager_support::convert_u32str_to_str(listview_detail->get_item_list()[static_cast<size_t>(index)]->get_tag()));
    }

    update_end_button();
}

void task_manager_window::listview_detail_column_click(listview_column_event_args_t &event)
{
    if(!event.column)
    {
        return;
    }

    size_t index = static_cast<size_t>(event.index);

    if(index > COLUMN_WINDOW_COUNT)
    {
        return;
    }

    if(index == sort_column_index)
    {
        sort_ascending = !sort_ascending;
    }
    else
    {
        sort_column_index = index;
        sort_ascending = true;
    }

    update_detail_list();
}

void task_manager_window::button_end_click(event_args_t &)
{
    if((confirmation_open || confirmation_pending) || (snapshot_request && snapshot_request->action))
    {
        return;
    }

    if(is_gpu_page_selected())
    {
        end_gpu_process();
        return;
    }

    bool detail_page_selected = tabcontrol_page->get_selected_index() == DETAIL_PAGE_INDEX;
    optional<uint64_t> target_session;
    optional<window_entry_t> target_window;

    if(detail_page_selected)
    {
        const application_snapshot_t *item = get_selected_application();

        if(!item)
        {
            show_task_error(language.get_text(U"status_select_application"));
            return;
        }

        target_session = item->session_id;
    }
    else
    {
        if(!selected_window)
        {
            show_task_error(language.get_text(U"status_select_window"));
            return;
        }

        target_window = selected_window;
    }

    auto retained = shared_from_this();
    confirmation_open = true;
    update_end_button();
    u32string result;

    try
    {
        result = messagebox(language.get_text(detail_page_selected ? U"status_end_prompt" : U"status_close_prompt"), language.get_text(detail_page_selected ? U"end_application" : U"close_window"), vector<messagebox_button_t>{{U"confirm", language.get_text(U"confirm")}, {U"cancel", language.get_text(U"cancel")}}, messagebox_icon_t::question, U"cancel", this);
    }
    catch(...)
    {
        confirmation_open = false;

        if(!get_closed() && !get_disposed())
        {
            cancel_confirmation();
            show_task_error(format_request_error(language.get_text(detail_page_selected ? U"status_end_failed" : U"status_close_failed"), current_exception()));
        }

        return;
    }

    confirmation_open = false;

    if(get_closed() || get_disposed())
    {
        return;
    }

    if(result != U"confirm")
    {
        update_end_button();
        return;
    }

    bool same_detail = (detail_page_selected && target_session) && (target_session == selected_detail_session_id);
    bool same_window = (((!detail_page_selected && target_window) && selected_window) && (target_window->session_id == selected_window->session_id)) && (target_window->window_id == selected_window->window_id);

    if((tabcontrol_page->get_selected_index() != (detail_page_selected ? DETAIL_PAGE_INDEX : WINDOW_PAGE_INDEX)) || (!same_detail && !same_window))
    {
        show_task_error(language.get_text(U"status_selection_changed"));
        update_end_button();
        return;
    }

    confirmation_session_id = target_session;
    confirmation_window = target_window;
    confirmation_pending = true;
    update_end_button();
    refresh_snapshot();
}

void task_manager_window::button_refresh_click(event_args_t &)
{
    if(is_gpu_page_selected())
    {
        gpu_sampler.request_refresh();
        return;
    }

    manual_snapshot_pending = true;
    refresh_snapshot();
}

task_manager_window::task_manager_window(const u32string &name) : task_manager_window_ui(name)
{
    set_startup_position(startup_position_t::center);
    total_physical_memory_bytes = get_total_physical_memory_bytes();
    set_title(language.get_text(U"title"));
    localize_column_text(*listview_window, {U"window", U"application", U"pid", U"session", U"visible"});
    localize_column_text(*listview_detail, {U"application", U"cpu", U"memory", U"gpu", U"session", U"pid", U"window_count"});
    label_window_hint->set_text(language.get_text(U"select_window"));
    tabpage_window->set_text(language.get_text(U"page_window"));
    tabpage_detail->set_text(language.get_text(U"page_detail"));
    tabpage_gpu->set_text(language.get_text(U"page_gpu"));
    button_end->set_text(language.get_text(U"end_application"));
    button_refresh->set_text(language.get_text(U"refresh"));
    label_gpu_summary->set_text(language.get_text(U"gpu_collecting"));
    combobox_gpu_adapter->set_enabled(false);
    update_gpu_columns();

    on_visible_changed += [this](control_base &, event_args_t &)
    {
        gpu_sampler.set_active(get_visible() && is_gpu_page_selected());
    };

    combobox_gpu_adapter->on_selection_changed += [this](control_base &, event_args_t &)
    {
        if(!updating_gpu)
        {
            listview_gpu->set_selected_index(NO_SELECTION_INDEX);
            update_gpu_row_list();
        }
    };

    button_gpu_group->on_click += [this](control_base &, event_args_t &)
    {
        gpu_grouped = !gpu_grouped;
        listview_gpu->set_selected_index(NO_SELECTION_INDEX);

        if(gpu_grouped && (gpu_sort_column == gpu_column_t::type))
        {
            gpu_sort_column = gpu_column_t::dedicated;
        }

        update_gpu_columns();
        update_gpu_row_list();
    };

    listview_gpu->on_selection_changed += [this](control_base &, event_args_t &)
    {
        if(!updating_gpu)
        {
            update_end_button();
        }
    };

    listview_gpu->on_column_click += [this](control_base &, listview_column_event_args_t &event)
    {
        if(event.column && (event.index < listview_gpu->get_column_list().get_size()))
        {
            auto index = event.index;

            if(gpu_grouped && (index >= static_cast<size_t>(gpu_column_t::type)))
            {
                index++;
            }

            auto column = static_cast<gpu_column_t>(index);
            gpu_sort_ascending = (column == gpu_sort_column) ? !gpu_sort_ascending : (column == gpu_column_t::name);
            gpu_sort_column = column;
            update_gpu_row_list();
        }
    };

    tabcontrol_page->on_selection_changed += [this](control_base &, event_args_t &event)
    {
        tabcontrol_page_selection_changed(event);
    };

    listview_window->on_selection_changed += [this](control_base &, event_args_t &event)
    {
        listview_window_selection_changed(event);
    };

    listview_window->on_row_double_click += [this](control_base &, listview_item_event_args_t &event)
    {
        listview_window_row_double_click(event);
    };

    listview_detail->on_selection_changed += [this](control_base &, event_args_t &event)
    {
        listview_detail_selection_changed(event);
    };

    listview_detail->on_column_click += [this](control_base &, listview_column_event_args_t &event)
    {
        listview_detail_column_click(event);
    };

    button_end->on_click += [this](control_base &, event_args_t &event)
    {
        button_end_click(event);
    };

    button_refresh->on_click += [this](control_base &, event_args_t &event)
    {
        button_refresh_click(event);
    };

    const auto INITIAL = get_rect();
    vector<pair<control *, rectangle_t>> initial_control_list;

    for(auto *item : get_control_list().get_item_list())
    {
        if(item->get_type() != U"menubar")
        {
            initial_control_list.emplace_back(item, item->get_rect());
        }
    }

    for(auto *item : tabpage_gpu->get_control_list().get_item_list())
    {
        initial_control_list.emplace_back(item, item->get_rect());
    }

    initial_control_list.emplace_back(listview_window.get(), listview_window->get_rect());
    initial_control_list.emplace_back(listview_detail.get(), listview_detail->get_rect());
    initial_control_list.emplace_back(label_window_hint.get(), label_window_hint->get_rect());

    on_size_changed += [this, INITIAL, initial_control_list = move(initial_control_list)](control_base &, event_args_t &)
    {
        const auto CURRENT = get_rect();
        const double HORIZONTAL_SCALE = static_cast<double>(CURRENT.width) / static_cast<double>(INITIAL.width);
        const double VERTICAL_SCALE = static_cast<double>(CURRENT.height) / static_cast<double>(INITIAL.height);

        auto horizontal = [HORIZONTAL_SCALE](uint64_t edge)
        {
            return static_cast<uint64_t>(round(static_cast<double>(edge) * HORIZONTAL_SCALE));
        };

        auto vertical = [VERTICAL_SCALE](uint64_t edge)
        {
            return static_cast<uint64_t>(round(static_cast<double>(edge) * VERTICAL_SCALE));
        };

        for(const auto &[item, source] : initial_control_list)
        {
            uint64_t left = horizontal(source.left);
            uint64_t top = vertical(source.top);
            item->set_rect({left, top, horizontal(source.left + source.width) - left, vertical(source.top + source.height) - top});
        }

        uint64_t list_width = tabcontrol_page->get_rect().width;
        list_width -= min(list_width, uint64_t{32u});
        uint64_t page_height = tabcontrol_page->get_rect().height;
        page_height -= min(page_height, tabcontrol_page->get_tab_size());
        auto hint = label_window_hint->get_rect();
        hint.height = min(hint.height, page_height);
        hint.top = min(hint.top, page_height - hint.height);
        hint.width = list_width;
        label_window_hint->set_rect(hint);

        for(const auto &view : {listview_window, listview_detail, listview_gpu})
        {
            auto rectangle = view->get_rect();
            rectangle.width = list_width;
            uint64_t bottom = (view == listview_window) ? hint.top : page_height;
            rectangle.height = min(rectangle.height, bottom - min(bottom, rectangle.top));
            view->set_rect(rectangle);
        }
    };
}

task_manager_window::~task_manager_window()
{
    gpu_sampler.set_active(false);
    on_visible_changed.clear();
    on_size_changed.clear();
    tabcontrol_page->on_selection_changed.clear();
    listview_window->on_selection_changed.clear();
    listview_window->on_row_double_click.clear();
    listview_detail->on_selection_changed.clear();
    listview_detail->on_column_click.clear();
    combobox_gpu_adapter->on_selection_changed.clear();
    button_gpu_group->on_click.clear();
    listview_gpu->on_selection_changed.clear();
    listview_gpu->on_column_click.clear();
    button_end->on_click.clear();
    button_refresh->on_click.clear();
}

void task_manager_window::update_snapshot_list(vector<application_snapshot_t> value)
{
    snapshot_list = move(value);

    sort(snapshot_list.begin(), snapshot_list.end(), [](const application_snapshot_t &left, const application_snapshot_t &right)
    {
        return left.session_id < right.session_id;
    });

    for(application_snapshot_t &item : snapshot_list)
    {
        sort(item.window_list.begin(), item.window_list.end(), [](const application_window_t &left, const application_window_t &right)
        {
            return left.id < right.id;
        });
    }

    update_window_list();
    update_detail_list();
    last_snapshot_error.clear();
}

void task_manager_window::show_task_error(const u32string &text)
{
    show_messagebox(text, get_title(), messagebox_icon_t::error, *this);
}

void task_manager_window::report_snapshot_error(const u32string &text, bool manual)
{
    if(manual || (last_snapshot_error != text))
    {
        last_snapshot_error = text;
        show_task_error(text);
    }
}

u32string task_manager_window::format_request_error(const u32string &prefix, exception_ptr error)
{
    if(!error)
    {
        return prefix;
    }

    try
    {
        rethrow_exception(error);
    }
    catch(const exception &detail)
    {
        return (prefix + U": ") + get_user_error_message(detail);
    }
    catch(...)
    {
        return prefix;
    }
}

void task_manager_window::request_snapshot(bool confirmation, bool manual)
{
    auto pending = make_shared<snapshot_request_t>();
    pending->confirmation = confirmation;
    pending->manual = manual;
    snapshot_request = pending;

    try
    {
        request_application_snapshot_list([pending](vector<application_snapshot_t> value, exception_ptr error)
        {
            pending->snapshot_list = move(value);
            pending->error = error;
            pending->ready = true;
        });
    }
    catch(...)
    {
        snapshot_request.reset();
        throw;
    }
}

void task_manager_window::request_action(uint64_t session_id, optional<uint64_t> window_id, bool detail_page_selected)
{
    auto pending = make_shared<snapshot_request_t>();
    pending->action = true;
    pending->detail_page = detail_page_selected;
    snapshot_request = pending;

    auto completed = [pending](bool succeeded, exception_ptr error)
    {
        pending->succeeded = succeeded;
        pending->error = error;
        pending->ready = true;
    };

    try
    {
        if(window_id)
        {
            request_close_application_window(session_id, *window_id, completed);
        }
        else
        {
            request_terminate_application(session_id, completed);
        }
    }
    catch(...)
    {
        snapshot_request.reset();
        throw;
    }
}

void task_manager_window::complete_confirmation()
{
    bool detail_page_selected = tabcontrol_page->get_selected_index() == DETAIL_PAGE_INDEX;
    bool same_detail = (detail_page_selected && confirmation_session_id) && (confirmation_session_id == selected_detail_session_id);
    bool same_window = ((((tabcontrol_page->get_selected_index() == WINDOW_PAGE_INDEX) && confirmation_window) && selected_window) && (confirmation_window->session_id == selected_window->session_id)) && (confirmation_window->window_id == selected_window->window_id);

    if(!same_detail && !same_window)
    {
        cancel_confirmation();
        show_task_error(language.get_text(U"status_selection_changed"));
        return;
    }

    uint64_t target_id = same_detail ? (*confirmation_session_id) : confirmation_window->session_id;

    auto application = find_if(snapshot_list.begin(), snapshot_list.end(), [target_id](const application_snapshot_t &item)
    {
        return item.session_id == target_id;
    });

    if(application == snapshot_list.end())
    {
        cancel_confirmation();
        return;
    }

    if(same_window)
    {
        auto entry = find_if(application->window_list.begin(), application->window_list.end(), [this](const application_window_t &item)
        {
            return item.id == confirmation_window->window_id;
        });

        if(entry == application->window_list.end())
        {
            cancel_confirmation();
            return;
        }
    }

    optional<uint64_t> target_window = same_window ? optional<uint64_t>{confirmation_window->window_id} : nullopt;
    cancel_confirmation();

    try
    {
        request_action(target_id, target_window, same_detail);
        update_end_button();
    }
    catch(const exception &)
    {
        show_task_error(language.get_text(same_detail ? U"status_end_failed" : U"status_close_failed"));
    }
}

void task_manager_window::complete_snapshot_request(const snapshot_request_t &request)
{
    if(request.action)
    {
        bool sent = !request.error && request.succeeded;

        if(!sent)
        {
            show_task_error(format_request_error(language.get_text(request.detail_page ? U"status_end_failed" : U"status_close_failed"), request.error));
        }

        next_snapshot_refresh = {};
        update_end_button();
        return;
    }

    if(request.error)
    {
        if(request.confirmation)
        {
            cancel_confirmation();
        }

        report_snapshot_error(format_request_error(language.get_text(U"status_refresh_failed"), request.error), request.manual || request.confirmation);
        return;
    }

    try
    {
        update_snapshot_list(request.snapshot_list);

        if(request.confirmation && confirmation_pending)
        {
            complete_confirmation();
        }
    }
    catch(...)
    {
        if(request.confirmation)
        {
            cancel_confirmation();
        }

        report_snapshot_error(format_request_error(language.get_text(U"status_refresh_failed"), current_exception()), request.manual || request.confirmation);
    }
}

void task_manager_window::refresh_snapshot()
{
    next_snapshot_refresh = {};
    pump_snapshot();
}

bool task_manager_window::is_gpu_page_selected() const
{
    return tabcontrol_page->get_selected_index() == GPU_PAGE_INDEX;
}

const gpu_adapter_t *task_manager_window::get_gpu_adapter() const
{
    auto index = combobox_gpu_adapter->get_selected_index();
    return ((index >= 0) && (static_cast<size_t>(index) < gpu_snapshot.adapter_list.size())) ? &gpu_snapshot.adapter_list[static_cast<size_t>(index)] : nullptr;
}

const gpu_process_t *task_manager_window::get_gpu_process() const
{
    auto index = listview_gpu->get_selected_index();
    return ((!gpu_grouped && (index >= 0)) && (static_cast<size_t>(index) < gpu_row_list.size())) ? &gpu_row_list[static_cast<size_t>(index)] : nullptr;
}

void task_manager_window::update_gpu_columns()
{
    vector<shared_ptr<listview_column>> column_list;

    auto add_column = [&](const u32string &name, uint64_t width)
    {
        column_list.push_back(make_shared<listview_column>(language.get_text(name), width));
    };

    add_column(gpu_grouped ? U"gpu_program_name" : U"gpu_process_name", gpu_grouped ? 244u : 194u);
    add_column(gpu_grouped ? U"gpu_pid_count" : U"pid", gpu_grouped ? 108u : 82u);

    if(!gpu_grouped)
    {
        add_column(U"gpu_type", 76u);
    }

    add_column(U"gpu_copy_channel", 133u);
    add_column(U"gpu_dedicated", 124u);
    add_column(U"gpu_shared", 124u);
    add_column(U"gpu_utilization", 153u);
    listview_gpu->get_column_list().assign(move(column_list));
    button_gpu_group->set_text(language.get_text(gpu_grouped ? U"gpu_show_pid" : U"gpu_show_group"));
}

void task_manager_window::update_gpu_adapter_list(gpu_snapshot_t value)
{
    auto previous = get_gpu_adapter();
    optional<uint64_t> selected = previous ? optional<uint64_t>{previous->luid} : nullopt;
    auto found = selected ? ranges::find(value.adapter_list, *selected, &gpu_adapter_t::luid) : value.adapter_list.end();
    auto index = (found == value.adapter_list.end()) ? (value.adapter_list.empty() ? NO_SELECTION_INDEX : int64_t{0}) : static_cast<int64_t>(distance(value.adapter_list.begin(), found));
    vector<u32string> name_list;

    for(const auto &adapter : value.adapter_list)
    {
        name_list.push_back(filesystem::path(adapter.name).u32string());
    }

    updating_gpu = true;

    if(gpu_snapshot.adapter_list.empty() || (found == value.adapter_list.end()))
    {
        listview_gpu->set_selected_index(NO_SELECTION_INDEX);
    }

    gpu_snapshot = move(value);
    gpu_snapshot_ready = true;

    if(combobox_gpu_adapter->get_item_list().get_item_list() != name_list)
    {
        combobox_gpu_adapter->get_item_list().assign(move(name_list));
    }

    combobox_gpu_adapter->set_enabled(index >= 0);
    combobox_gpu_adapter->set_selected_index(index);
    updating_gpu = false;
    update_gpu_row_list();
}

u32string task_manager_window::get_gpu_process_name(const gpu_process_t &process)
{
    if(!process.name.empty())
    {
        try
        {
            return filesystem::path(process.name).u32string();
        }
        catch(const system_error &)
        {
        }
    }

    return U"PID " + task_manager_support::convert_str_to_u32str(to_string(process.pid));
}

void task_manager_window::update_gpu_row_list()
{
    const auto *adapter = get_gpu_adapter();
    auto previous_index = listview_gpu->get_selected_index();
    auto previous_offset = listview_access::get_offset(*listview_gpu);
    optional<gpu_process_t> previous;
    optional<gpu_process_t> anchor;

    if((previous_index >= 0) && (static_cast<size_t>(previous_index) < gpu_row_list.size()))
    {
        previous = gpu_row_list[static_cast<size_t>(previous_index)];
    }

    if(previous_offset < gpu_row_list.size())
    {
        anchor = gpu_row_list[static_cast<size_t>(previous_offset)];
    }

    auto is_same_row = [this](const gpu_process_t &first, const gpu_process_t &second)
    {
        return gpu_grouped ? (first.name == second.name) : ((first.pid == second.pid) && (first.creation_time == second.creation_time));
    };

    gpu_row_list.clear();
    vector<pair<u32string, vector<u32string>>> row_list;
    auto selected = NO_SELECTION_INDEX;
    bool high_load = false;

    if(adapter)
    {
        auto get_number = [](auto value)
        {
            return task_manager_support::convert_str_to_u32str(to_string(value));
        };

        auto get_memory = [](optional<uint64_t> usage, uint64_t capacity)
        {
            static constexpr double GIBIBYTE_BYTE_COUNT = 1073741824.0;

            if(!usage)
            {
                return u32string{U"—"};
            }

            return task_manager_support::convert_str_to_u32str(format("{:.1f}/{:.1f}", static_cast<double>(*usage) / GIBIBYTE_BYTE_COUNT, static_cast<double>(capacity) / GIBIBYTE_BYTE_COUNT));
        };

        auto graphics = static_cast<size_t>(ranges::count(adapter->process_list, true, &gpu_process_t::graphics));
        auto compute = static_cast<size_t>(ranges::count(adapter->process_list, true, &gpu_process_t::compute));
        bool nvml = adapter->graphics_available || adapter->compute_available;
        auto summary = ((language.get_text(U"gpu_dedicated") + U" ") + get_memory(adapter->dedicated, adapter->dedicated_capacity)) + ((U"  " + language.get_text(U"gpu_shared")) + (U" " + get_memory(adapter->shared, adapter->shared_capacity)));
        auto pid_count = ((nvml || adapter->process_data_available) || !adapter->process_list.empty()) ? get_number(adapter->process_list.size()) : U"\u2014";
        summary += (U" GiB\n" + language.get_text(U"gpu_pids")) + (U": " + pid_count);

        if(nvml)
        {
            auto graphics_text = adapter->graphics_available ? get_number(graphics) : u32string{U"—"};
            auto compute_text = adapter->compute_available ? get_number(compute) : u32string{U"—"};
            summary += ((U" (G=" + graphics_text) + U" / C=") + (compute_text + U")");
        }

        label_gpu_summary->set_text(summary);
        high_load = adapter->nvidia && (max(graphics, compute) >= GPU_HIGH_LOAD_PID_COUNT);
        gpu_row_list = gpu_grouped ? gpu_usage::group_process_list(adapter->process_list) : adapter->process_list;
        gpu_usage::sort_process_list(gpu_row_list, gpu_sort_column, gpu_sort_ascending);

        for(const auto &process : gpu_row_list)
        {
            auto name = get_gpu_process_name(process);
            auto key = gpu_grouped ? name : get_number(process.pid);
            vector<u32string> text_list{name, gpu_grouped ? get_number(process.pid_count) : key};

            if(!gpu_grouped)
            {
                u32string type = process.graphics ? (process.compute ? U"G+C" : U"G") : (process.compute ? U"C" : U"PDH");
                text_list.push_back(move(type));
            }

            text_list.push_back(process.utilization_copy_available ? get_number(process.copy_channel_set.size()) : U"\u2014");
            text_list.push_back(process.dedicated_available ? format_memory(process.dedicated) : U"\u2014");
            text_list.push_back(process.shared_available ? format_memory(process.shared) : U"\u2014");
            auto utilization_3d = process.utilization_3d_available ? format_percent(process.utilization_3d) : U"\u2014";
            auto utilization_copy = process.utilization_copy_available ? format_percent(process.utilization_copy) : U"\u2014";
            text_list.push_back((utilization_3d + U" / ") + utilization_copy);

            if(previous && is_same_row(process, *previous))
            {
                selected = static_cast<int64_t>(row_list.size());
            }

            if(anchor && is_same_row(process, *anchor))
            {
                previous_offset = row_list.size();
            }

            row_list.emplace_back(move(key), move(text_list));
        }
    }
    else
    {
        label_gpu_summary->set_text(language.get_text(gpu_snapshot_ready ? U"gpu_no_adapter" : U"gpu_collecting"));
    }

    label_gpu_summary->set_foreground_color(high_load ? GPU_HIGH_LOAD_COLOR : render_style::TEXT_FOREGROUND_COLOR);
    updating_gpu = true;
    update_item_list(*listview_gpu, move(row_list));

    if(listview_gpu->get_selected_index() != selected)
    {
        listview_gpu->set_selected_index(selected);
    }

    listview_access::restore_offset(*listview_gpu, previous_offset);
    updating_gpu = false;
    update_end_button();
}

void task_manager_window::poll_gpu_snapshot()
{
    auto value = gpu_sampler.take_snapshot();

    if(!value)
    {
        return;
    }

    if(value->failed)
    {
        if(!gpu_failed || value->manual)
        {
            show_task_error(language.get_text(U"gpu_refresh_failed"));
        }

        gpu_failed = true;
        return;
    }

    gpu_failed = false;
    update_gpu_adapter_list(move(*value));
}

void task_manager_window::end_gpu_process()
{
    auto selection = get_gpu_process();

    if(!selection || (selection->creation_time == 0u))
    {
        return;
    }

    auto retained = get_retained_owner();
    auto pid = selection->pid;
    auto creation_time = selection->creation_time;
    auto name = get_gpu_process_name(*selection);
    auto pid_text = task_manager_support::convert_str_to_u32str(to_string(pid));
    auto prompt = (language.get_text(U"gpu_end_prompt") + U"\n") + ((name + U" (PID ") + (pid_text + U")"));
    confirmation_open = true;
    update_end_button();
    u32string answer;

    try
    {
        answer = messagebox(prompt, language.get_text(U"gpu_end_process"), vector<messagebox_button_t>{{U"confirm", language.get_text(U"confirm")}, {U"cancel", language.get_text(U"cancel")}}, messagebox_icon_t::question, U"cancel", this);
    }
    catch(...)
    {
        confirmation_open = false;

        if(!get_closed() && !get_disposed())
        {
            show_task_error(format_request_error(language.get_text(U"gpu_end_failed"), current_exception()));
            update_end_button();
        }

        return;
    }

    confirmation_open = false;

    if(get_closed() || get_disposed())
    {
        return;
    }

    if(answer == U"confirm")
    {
        auto current = get_gpu_process();

        if((!is_gpu_page_selected() || !current) || ((current->pid != pid) || (current->creation_time != creation_time)))
        {
            show_task_error(language.get_text(U"status_selection_changed"));
        }
        else if(!gpu_usage::end_process(pid, creation_time))
        {
            show_task_error(language.get_text(U"gpu_end_failed"));
        }
        else
        {
            listview_gpu->set_selected_index(NO_SELECTION_INDEX);
            gpu_sampler.request_refresh();
        }
    }

    update_end_button();
}

void task_manager_window::pump_snapshot()
{
    if(get_closed())
    {
        return;
    }

    if(is_gpu_page_selected())
    {
        poll_gpu_snapshot();
    }

    if(snapshot_request)
    {
        if(!snapshot_request->ready)
        {
            return;
        }

        auto completed = exchange(snapshot_request, {});
        complete_snapshot_request(*completed);
    }

    auto now = chrono::steady_clock::now();

    if(snapshot_request || (now < next_snapshot_refresh))
    {
        return;
    }

    next_snapshot_refresh = now + SNAPSHOT_INTERVAL;
    bool manual = exchange(manual_snapshot_pending, false) || confirmation_pending;

    try
    {
        request_snapshot(confirmation_pending, manual);
    }
    catch(const exception &error)
    {
        if(confirmation_pending)
        {
            cancel_confirmation();
        }

        report_snapshot_error((language.get_text(U"status_refresh_failed") + U": ") + get_user_error_message(error), manual);
    }
}