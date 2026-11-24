#include "task_manager_window.h"
#include "application_support.h"
#include "driver/system_memory.h"
#include <easyvrui.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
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

    bool detail_page_selected = tabcontrol_page->get_selected_index() == DETAIL_PAGE_INDEX;
    optional<uint64_t> target_session;
    optional<window_entry_t> target_window;

    if(detail_page_selected)
    {
        const application_snapshot_t *item = get_selected_application();

        if(!item)
        {
            set_error_text(language.get_text(U"status_select_application"));
            return;
        }

        target_session = item->session_id;
    }
    else
    {
        if(!selected_window)
        {
            set_error_text(language.get_text(U"status_select_window"));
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
            set_error_text(format_request_error(language.get_text(detail_page_selected ? U"status_end_failed" : U"status_close_failed"), current_exception()));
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

    if(((tabcontrol_page->get_selected_index() == DETAIL_PAGE_INDEX) != detail_page_selected) || (!same_detail && !same_window))
    {
        set_error_text(language.get_text(U"status_selection_changed"));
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
    button_end->set_text(language.get_text(U"end_application"));
    button_refresh->set_text(language.get_text(U"refresh"));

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

        for(const auto &view : {listview_window, listview_detail})
        {
            auto rectangle = view->get_rect();
            rectangle.width = list_width;
            view->set_rect(rectangle);
        }

        auto hint = label_window_hint->get_rect();
        hint.width = list_width;
        label_window_hint->set_rect(hint);
    };
}

task_manager_window::~task_manager_window()
{
    on_size_changed.clear();
    tabcontrol_page->on_selection_changed.clear();
    listview_window->on_selection_changed.clear();
    listview_window->on_row_double_click.clear();
    listview_detail->on_selection_changed.clear();
    listview_detail->on_column_click.clear();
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

    if(label_error->get_text().starts_with(language.get_text(U"status_refresh_failed")))
    {
        set_error_text(U"");
    }
}

void task_manager_window::set_error_text(const u32string &text)
{
    label_error->set_text(text);
    label_error->set_visible(!text.empty());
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

void task_manager_window::request_snapshot(bool confirmation)
{
    auto pending = make_shared<snapshot_request_t>();
    pending->confirmation = confirmation;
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
    bool same_window = (((!detail_page_selected && confirmation_window) && selected_window) && (confirmation_window->session_id == selected_window->session_id)) && (confirmation_window->window_id == selected_window->window_id);

    if(!same_detail && !same_window)
    {
        cancel_confirmation();
        set_error_text(language.get_text(U"status_selection_changed"));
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
        set_error_text(language.get_text(same_detail ? U"status_end_failed" : U"status_close_failed"));
    }
}

void task_manager_window::complete_snapshot_request(const snapshot_request_t &request)
{
    if(request.action)
    {
        bool sent = !request.error && request.succeeded;
        set_error_text(sent ? u32string{} : format_request_error(language.get_text(request.detail_page ? U"status_end_failed" : U"status_close_failed"), request.error));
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

        set_error_text(format_request_error(language.get_text(U"status_refresh_failed"), request.error));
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

        set_error_text(format_request_error(language.get_text(U"status_refresh_failed"), current_exception()));
    }
}

void task_manager_window::refresh_snapshot()
{
    next_snapshot_refresh = {};
    pump_snapshot();
}

void task_manager_window::pump_snapshot()
{
    if(get_closed())
    {
        return;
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

    try
    {
        request_snapshot(confirmation_pending);
    }
    catch(const exception &error)
    {
        if(confirmation_pending)
        {
            cancel_confirmation();
        }

        set_error_text((language.get_text(U"status_refresh_failed") + U": ") + get_user_error_message(error));
    }
}