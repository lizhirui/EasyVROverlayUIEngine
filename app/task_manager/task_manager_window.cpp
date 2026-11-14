#include "task_manager_window.h"
#include "driver/system_memory.h"
#include "easyvr/client/connection.h"
#include "easyvr/common/error.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/label.h"
#include "easyvr/control/listview.h"
#include "easyvr/control/reference_object.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/dialog/messagebox.h"
#include "easyvr/geometry/pose.h"
#include "easyvr/geometry/quat.h"
#include "easyvr/geometry/vec3.h"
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
#include <utility>
#include <vector>

using namespace std;
using namespace easyvr;

u32string task_manager_window::format_memory(uint64_t byte_count)
{
    ostringstream output;
    ((output << fixed) << setprecision(1)) << (static_cast<double>(byte_count) / MEBIBYTE_BYTE_COUNT);
    return convert_str_to_u32str(output.str()) + U" MB";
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

bool task_manager_window::is_same_row_list(const vector<listview_row_t> &left, const vector<listview_row_t> &right)
{
    if(left.size() != right.size())
    {
        return false;
    }

    for(size_t index = 0u;index < left.size();index++)
    {
        if(((left[index].id != right[index].id) || (left[index].cell_list != right[index].cell_list)) || (left[index].icon != right[index].icon))
        {
            return false;
        }
    }

    return true;
}

u32string task_manager_window::format_percent(double value) const
{
    if(!isfinite(value))
    {
        return language.get_text(U"unavailable");
    }

    ostringstream output;
    (((output << fixed) << setprecision(1)) << value) << '%';
    return convert_str_to_u32str(output.str());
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
    vector<listview_row_t> row_list;

    for(const application_snapshot_t &application : snapshot_list)
    {
        for(const application_window_t &entry : application.window_list)
        {
            u32string window_name = entry.title;
            u32string application_name = application.name.empty() ? language.get_text(U"application") : application.name;
            u32string process_id = convert_str_to_u32str(to_string(application.process_id));
            u32string session_id = convert_str_to_u32str(to_string(application.session_id));
            u32string visibility = entry.visible ? language.get_text(U"visible") : language.get_text(U"hidden");
            row_list.push_back(listview_row_t{entry.id, {move(window_name), move(application_name), move(process_id), move(session_id), move(visibility)}, {}});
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

    if(!is_same_row_list(window_list->get_row_list(), row_list))
    {
        window_list->set_row_list(move(row_list));
    }

    if(window_list->get_selected_index() != selected_index)
    {
        window_list->set_selected_index(selected_index);
    }

    updating_window_list = false;
    u32string hint = window_entry_list.empty() ? language.get_text(U"window_empty") : language.get_text(U"select_window");

    if(window_hint->get_text() != hint)
    {
        window_hint->set_text(hint);
        window_hint->set_visible(window_entry_list.empty());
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

    vector<listview_row_t> row_list;
    row_list.reserve(order_list.size());
    int64_t selected_index = NO_SELECTION_INDEX;

    for(size_t index = 0u;index < order_list.size();index++)
    {
        const application_snapshot_t &item = snapshot_list[order_list[index]];
        u32string name = item.name.empty() ? language.get_text(U"application") : item.name;
        u32string memory = ((format_memory(item.memory_bytes) + U" (") + format_memory_percent(item.memory_bytes)) + U")";
        row_list.push_back(listview_row_t{item.session_id, {move(name), format_percent(item.cpu_percent), move(memory), format_percent(item.gpu_percent), convert_str_to_u32str(to_string(item.session_id)), convert_str_to_u32str(to_string(item.process_id)), convert_str_to_u32str(to_string(item.window_list.size()))}, {}});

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

    if(!is_same_row_list(detail_list->get_row_list(), row_list))
    {
        detail_list->set_row_list(move(row_list));
    }

    if(detail_list->get_selected_index() != selected_index)
    {
        detail_list->set_selected_index(selected_index);
    }

    updating_detail_list = false;
    update_end_button();
}

void task_manager_window::update_end_button()
{
    bool detail_page = page_tab->get_selected_index() == DETAIL_PAGE_INDEX;
    u32string label = language.get_text(detail_page ? U"end_application" : U"close_window");

    if(end_button->get_text() != label)
    {
        end_button->set_text(label);
    }

    end_button->set_enabled((((detail_page ? (get_selected_application() != nullptr) : selected_window.has_value()) && !confirmation_pending) && (!snapshot_request || !snapshot_request->action)) && (!confirmation_dialog || confirmation_dialog->get_closed()));
}

void task_manager_window::cancel_confirmation()
{
    confirmation_pending = false;
    confirmation_session_id.reset();
    confirmation_window.reset();
    update_end_button();
}

void task_manager_window::page_tab_selection_changed(event_data_t &)
{
    update_end_button();
}

void task_manager_window::window_list_selection_changed(event_data_t &)
{
    if(updating_window_list)
    {
        return;
    }

    int64_t index = window_list->get_selected_index();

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

void task_manager_window::window_list_row_double_click(event_data_t &event)
{
    int64_t index = window_list->get_selected_index();

    if(event.data.contains(U"row_index"))
    {
        index = static_cast<int64_t>(event.data.get_property<uint64_t>(U"row_index"));
    }

    if((index < 0) || (static_cast<size_t>(index) >= window_entry_list.size()))
    {
        return;
    }

    selected_window = window_entry_list[static_cast<size_t>(index)];
    selected_detail_session_id = selected_window->session_id;
    update_detail_list();
    page_tab->set_selected_index(DETAIL_PAGE_INDEX);
}

void task_manager_window::detail_list_selection_changed(event_data_t &)
{
    if(updating_detail_list)
    {
        return;
    }

    int64_t index = detail_list->get_selected_index();

    if((index < 0) || (static_cast<size_t>(index) >= detail_list->get_row_list().size()))
    {
        selected_detail_session_id.reset();
    }
    else
    {
        selected_detail_session_id = detail_list->get_row_list()[static_cast<size_t>(index)].id;
    }

    update_end_button();
}

void task_manager_window::detail_list_column_click(event_data_t &event)
{
    if(!event.data.contains(U"column_index"))
    {
        return;
    }

    size_t index = static_cast<size_t>(event.data.get_property<uint64_t>(U"column_index"));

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

void task_manager_window::button_end_click(event_data_t &)
{
    if(confirmation_dialog && !confirmation_dialog->get_closed())
    {
        return;
    }

    confirmation_dialog.reset();
    bool detail_page = page_tab->get_selected_index() == DETAIL_PAGE_INDEX;

    if(detail_page)
    {
        const application_snapshot_t *item = get_selected_application();

        if(!item)
        {
            set_error_text(language.get_text(U"status_select_application"));
            return;
        }

        confirmation_session_id = item->session_id;
    }
    else
    {
        if(!selected_window)
        {
            set_error_text(language.get_text(U"status_select_window"));
            return;
        }

        confirmation_window = selected_window;
    }

    confirmation_dialog = make_shared<messagebox>(U"task_manager_confirmation");
    confirmation_dialog->set_title(language.get_text(detail_page ? U"end_application" : U"close_window"));
    confirmation_dialog->set_message(language.get_text(detail_page ? U"status_end_prompt" : U"status_close_prompt"));
    confirmation_dialog->set_button_list({{U"confirm", language.get_text(U"confirm")}, {U"cancel", language.get_text(U"cancel")}});
    weak_ptr<control_base> weak_owner = weak_from_this();

    confirmation_dialog->on_dialog_finished += [weak_owner](control_base &, event_data_t &event)
    {
        auto item = dynamic_pointer_cast<task_manager_window>(weak_owner.lock());

        if(item && !item->get_closed())
        {
            item->confirmation_dialog_finished(event);
        }
    };

    confirmation_dialog->show_dialog(*this);
    update_end_button();
}

void task_manager_window::confirmation_dialog_finished(event_data_t &event)
{
    bool accepted = event.data.get_property<u32string>(U"result") == U"confirm";
    optional<uint64_t> target_session = confirmation_session_id;
    optional<window_entry_t> target_window = confirmation_window;
    cancel_confirmation();

    if(!accepted)
    {
        return;
    }

    bool detail_page = page_tab->get_selected_index() == DETAIL_PAGE_INDEX;
    bool same_detail = (detail_page && target_session) && (target_session == selected_detail_session_id);
    bool same_window = (((!detail_page && target_window) && selected_window) && (target_window->session_id == selected_window->session_id)) && (target_window->window_id == selected_window->window_id);

    if(!same_detail && !same_window)
    {
        set_error_text(language.get_text(U"status_selection_changed"));
        return;
    }

    confirmation_session_id = target_session;
    confirmation_window = target_window;
    confirmation_pending = true;
    update_end_button();
    refresh_snapshot();
}

void task_manager_window::button_refresh_click(event_data_t &)
{
    refresh_snapshot();
}

void task_manager_window::task_manager_window_shown(control_base &, event_data_t &)
{
    if(!initial_placement_pending)
    {
        return;
    }

    update_initial_placement();

    if(initial_placement_pending)
    {
        hide();
    }
}

task_manager_window::task_manager_window(const u32string &name) : window(name)
{
    total_physical_memory_bytes = get_total_physical_memory_bytes();
    set_title(language.get_text(U"title"));
    set_rect(WINDOW_RECTANGLE);
    set_physical_scale(WINDOW_PHYSICAL_SCALE);
    page_tab = make_shared<tabcontrol>(U"page_tab");
    page_tab->set_rect(TAB_RECTANGLE);
    auto window_page = make_shared<tabpage>(U"window_page");
    window_list = make_shared<listview>(U"window_list");
    window_list->set_rect(PAGE_LIST_RECTANGLE);
    window_list->set_column_list({{language.get_text(U"window"), 300u}, {language.get_text(U"application"), 220u}, {language.get_text(U"pid"), 90u}, {language.get_text(U"session"), 135u}, {language.get_text(U"visible"), 130u}});
    window_page->get_control_list().add(window_list);
    window_hint = make_shared<label>(U"window_hint");
    window_hint->set_rect(PAGE_HINT_RECTANGLE);
    window_hint->set_text(language.get_text(U"select_window"));
    window_page->get_control_list().add(window_hint);
    page_tab->tabpage_list.add(window_page, language.get_text(U"page_window"));
    auto detail_page = make_shared<tabpage>(U"detail_page");
    detail_list = make_shared<listview>(U"detail_list");
    detail_list->set_rect(PAGE_LIST_RECTANGLE);
    detail_list->set_column_list({{language.get_text(U"application"), 200u}, {language.get_text(U"cpu"), 90u}, {language.get_text(U"memory"), 170u}, {language.get_text(U"gpu"), 90u}, {language.get_text(U"session"), 145u}, {language.get_text(U"pid"), 90u}, {language.get_text(U"window_count"), 105u}});
    detail_page->get_control_list().add(detail_list);
    page_tab->tabpage_list.add(detail_page, language.get_text(U"page_detail"));
    get_control_list().add(page_tab);
    error_label = make_shared<label>(U"error");
    error_label->set_rect(STATUS_RECTANGLE);
    error_label->set_visible(false);
    get_control_list().add(error_label);
    end_button = make_shared<button>(U"end_button");
    end_button->set_rect(END_BUTTON_RECTANGLE);
    end_button->set_text(language.get_text(U"end_application"));
    end_button->set_enabled(false);
    get_control_list().add(end_button);
    refresh_button = make_shared<button>(U"refresh_button");
    refresh_button->set_rect(REFRESH_BUTTON_RECTANGLE);
    refresh_button->set_text(language.get_text(U"refresh"));
    get_control_list().add(refresh_button);

    page_tab->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        page_tab_selection_changed(event);
    };

    window_list->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        window_list_selection_changed(event);
    };

    window_list->on_row_double_click += [this](control_base &, event_data_t &event)
    {
        window_list_row_double_click(event);
    };

    detail_list->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        detail_list_selection_changed(event);
    };

    detail_list->on_column_click += [this](control_base &, event_data_t &event)
    {
        detail_list_column_click(event);
    };

    end_button->on_click += [this](control_base &, event_data_t &event)
    {
        button_end_click(event);
    };

    refresh_button->on_click += [this](control_base &, event_data_t &event)
    {
        button_refresh_click(event);
    };

    on_shown += [this](control_base &source, event_data_t &event)
    {
        task_manager_window_shown(source, event);
    };
}

task_manager_window::~task_manager_window()
{
    if(confirmation_dialog)
    {
        confirmation_dialog->on_dialog_finished.clear();
    }

    page_tab->on_selection_changed.clear();
    window_list->on_selection_changed.clear();
    window_list->on_row_double_click.clear();
    detail_list->on_selection_changed.clear();
    detail_list->on_column_click.clear();
    end_button->on_click.clear();
    refresh_button->on_click.clear();
    on_shown.clear();
}

void task_manager_window::update_initial_placement()
{
    if(get_closed() || !initial_placement_pending)
    {
        return;
    }

    auto &runtime = get_runtime();
    auto head = runtime.frame_map.find(get_reference_object_type_name(reference_object_type_t::head));
    auto reference = runtime.get_reference(*this);

    if(((head == runtime.frame_map.end()) || !head->second) || !reference)
    {
        return;
    }

    double width = get_physical_width();
    double height = get_physical_height();
    pose_t offset{vec3_t{-width * 0.5, height * 0.5, -WINDOW_DISTANCE}, quat_t{}};
    auto local = reference->get_inverse() * ((*head->second) * offset);
    set_position(local.position);
    set_rotation(local.rotation.get_euler_angle_vector());
    initial_placement_pending = false;

    if(!get_visible())
    {
        show();
    }
}

vector<application_snapshot_t> task_manager_window::read_snapshot(const json &value)
{
    REQUIRE(value.is_array(), error_key_t::operation_failed);
    vector<application_snapshot_t> result;
    result.reserve(value.size());

    for(const auto &item : value)
    {
        application_snapshot_t application;
        application.session_id = item.at("session_id").get<uint64_t>();
        application.process_id = item.at("process_id").get<uint32_t>();
        application.name = convert_str_to_u32str(item.at("name").get<string>());
        application.memory_bytes = item.at("memory_bytes").get<uint64_t>();
        application.cpu_percent = item.at("cpu_percent").get<double>();
        application.gpu_percent = item.at("gpu_percent").get<double>();

        for(const auto &entry : item.at("window_list"))
        {
            application.window_list.push_back(application_window_t{entry.at("id").get<uint64_t>(), convert_str_to_u32str(entry.at("name").get<string>()), convert_str_to_u32str(entry.at("title").get<string>()), entry.at("visible").get<bool>()});
        }

        result.push_back(move(application));
    }

    return result;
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

    if(error_label->get_text().starts_with(language.get_text(U"status_refresh_failed")))
    {
        set_error_text(U"");
    }
}

void task_manager_window::set_error_text(const u32string &text)
{
    error_label->set_text(text);
    error_label->set_visible(!text.empty());
}

void task_manager_window::send_snapshot_request(json request, bool confirmation, bool action, bool detail_page)
{
    auto pending = make_shared<snapshot_request_t>();
    pending->confirmation = confirmation;
    pending->action = action;
    pending->detail_page = detail_page;
    snapshot_request = pending;

    try
    {
        get_runtime().get_connection().send(move(request), [pending](const json &response)
        {
            pending->response = response;
            pending->ready = true;
        });
    }
    catch(...)
    {
        snapshot_request.reset();
        throw;
    }
}

void task_manager_window::complete_confirmation()
{
    bool detail_page = page_tab->get_selected_index() == DETAIL_PAGE_INDEX;
    bool same_detail = (detail_page && confirmation_session_id) && (confirmation_session_id == selected_detail_session_id);
    bool same_window = (((!detail_page && confirmation_window) && selected_window) && (confirmation_window->session_id == selected_window->session_id)) && (confirmation_window->window_id == selected_window->window_id);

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

    json request{{"op", "application_terminate"}, {"target_session_id", target_id}};

    if(same_window)
    {
        request["window"] = confirmation_window->window_id;
    }

    cancel_confirmation();

    try
    {
        send_snapshot_request(move(request), false, true, same_detail);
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
        auto value = request.response.find("value");
        bool sent = ((request.response.value("ok", false) && (value != request.response.end())) && value->is_boolean()) && value->get<bool>();
        set_error_text(sent ? u32string{} : language.get_text(request.detail_page ? U"status_end_failed" : U"status_close_failed"));
        next_snapshot_refresh = {};
        update_end_button();
        return;
    }

    try
    {
        if(!request.response.value("ok", false))
        {
            if(request.confirmation)
            {
                cancel_confirmation();
            }

            set_error_text(language.get_text(U"status_refresh_failed"));
            return;
        }

        update_snapshot_list(read_snapshot(request.response.at("value")));

        if(request.confirmation && confirmation_pending)
        {
            complete_confirmation();
        }
    }
    catch(const exception &error)
    {
        if(request.confirmation)
        {
            cancel_confirmation();
        }

        set_error_text((language.get_text(U"status_refresh_failed") + U": ") + convert_str_to_u32str(get_error_message(error)));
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
        send_snapshot_request(json{{"op", "application_list"}}, confirmation_pending);
    }
    catch(const exception &error)
    {
        if(confirmation_pending)
        {
            cancel_confirmation();
        }

        set_error_text((language.get_text(U"status_refresh_failed") + U": ") + convert_str_to_u32str(get_error_message(error)));
    }
}