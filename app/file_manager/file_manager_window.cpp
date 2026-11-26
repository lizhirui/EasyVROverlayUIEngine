#include "file_manager_window.h"
#include "driver/configuration_file.h"
#include "../../sdk/engine_interface/src/driver/shell/shell_management.h"
#include <easyvrui/control/file_address_bar.h>
#include <cmath>
#include <json.hpp>
#include "application_support.h"
#include <easyvrui.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <cwctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

class file_manager_window::listview_access : public listview
{
    public:
        static optional<size_t> get_visible_item(const listview &item)
        {
            auto query = &listview_access::get_item_index_at;
            return (item.*query)(0.5, static_cast<double>(item.get_header_height()) + 0.5);
        }
};

wstring file_manager_window::get_lowercase_text(const wstring &value) const
{
    wstring result = value;

    transform(result.begin(), result.end(), result.begin(), [](wchar_t character)
    {
        return static_cast<wchar_t>(towlower(character));
    });

    return result;
}

u32string file_manager_window::get_display_text(wstring text) const
{
    static constexpr wchar_t HIGH_FIRST = 0xd800;
    static constexpr wchar_t HIGH_LAST = 0xdbff;
    static constexpr wchar_t LOW_FIRST = 0xdc00;
    static constexpr wchar_t LOW_LAST = 0xdfff;

    for(size_t index = 0u;index < text.size();index++)
    {
        wchar_t character = text[index];

        if(((((character >= HIGH_FIRST) && (character <= HIGH_LAST)) && ((index + 1u) < text.size())) && (text[index + 1u] >= LOW_FIRST)) && (text[index + 1u] <= LOW_LAST))
        {
            index++;
        }
        else if((character >= HIGH_FIRST) && (character <= LOW_LAST))
        {
            text[index] = L'\ufffd';
        }
    }

    return file_manager_support::convert_wstr_to_u32str(text);
}

u32string file_manager_window::get_path_text(const filesystem::path &path) const
{
    return get_display_text(path.wstring());
}

u32string file_manager_window::get_drive_text(const drive_entry_t &drive) const
{
    if(!drive.display_name.empty())
    {
        return drive.display_name;
    }

    auto name = drive.label.empty() ? get_drive_type_text(drive) : file_manager_support::convert_wstr_to_u32str(drive.label);
    auto device = drive.path.root_name().empty() ? get_path_text(drive.path) : get_path_text(drive.path.root_name());
    auto result = ((name + U" (") + device) + U")";

    if(!drive.network_target.empty())
    {
        result += U" \u2014 " + drive.network_target;
    }

    return result;
}

u32string file_manager_window::get_drive_type_text(const drive_entry_t &drive) const
{
    switch(drive.type)
    {
        case drive_type_t::local:
        {
            return language.get_text("drive_local");
        }

        case drive_type_t::removable:
        {
            return language.get_text("drive_removable");
        }

        case drive_type_t::network:
        {
            return language.get_text("drive_network");
        }

        case drive_type_t::optical:
        {
            return language.get_text("drive_optical");
        }
    }

    return language.get_text("drive_generic");
}

u32string file_manager_window::get_size_text(uint64_t byte_count) const
{
    return file_manager_support::convert_wstr_to_u32str(drive_management::get_byte_count_text(byte_count));
}

u32string file_manager_window::get_modified_text(const filesystem::path &path) const
{
    error_code operation_error;
    auto file_time = filesystem::last_write_time(path, operation_error);

    if(operation_error)
    {
        return {};
    }

    auto system_time = chrono::system_clock::now() + (file_time - filesystem::file_time_type::clock::now());
    time_t timestamp = chrono::system_clock::to_time_t(system_time);
    tm local{};

    if(localtime_s(&local, &timestamp) != 0)
    {
        return {};
    }

    wostringstream output;
    output << put_time(&local, L"%Y-%m-%d %H:%M");
    return file_manager_support::convert_wstr_to_u32str(output.str());
}

uint32_t file_manager_window::get_icon_size() const
{
    return icon_view::get_icon_size(view_mode, icon_view_entry ? icon_view_entry->get_font() : font_t{});
}

shared_ptr<const drawing_image> file_manager_window::get_placeholder_icon(placeholder_icon_type_t type, uint32_t size)
{
    uint64_t key = (static_cast<uint64_t>(type) << 32u) | static_cast<uint64_t>(size);
    auto cached = placeholder_icon_map.find(key);

    if(cached != placeholder_icon_map.end())
    {
        return cached->second;
    }

    auto file_icon = shell.get_default_icon(type == placeholder_icon_type_t::folder, type == placeholder_icon_type_t::drive, size);
    placeholder_icon_map.emplace(key, file_icon);
    return file_icon;
}

shared_ptr<const drawing_image> file_manager_window::get_display_icon(const entry_t &entry, uint32_t size, bool drive)
{
    if(entry.icon)
    {
        return entry.icon;
    }

    if(!entry.path.empty())
    {
        auto cached = shell.get_cached_item_info(entry.path, size);

        if(cached && cached->icon)
        {
            return cached->icon;
        }
    }

    placeholder_icon_type_t type = drive ? placeholder_icon_type_t::drive : (entry.directory ? placeholder_icon_type_t::folder : placeholder_icon_type_t::file);
    return get_placeholder_icon(type, size);
}

pair<size_t, size_t> file_manager_window::get_visible_entry_range() const
{
    size_t first = 0u;
    size_t count = 0u;

    if((view_mode == file_view_mode_t::details) || (view_mode == file_view_mode_t::list))
    {
        auto cell = listview_access::get_visible_item(*listview_entry);
        first = cell.value_or(0u);
        count = static_cast<size_t>(listview_entry->get_rect().height / listview_entry->get_row_height()) + size_t{2u};
    }
    else
    {
        first = static_cast<size_t>(icon_view_entry->find_visible_item_index());
        count = static_cast<size_t>(icon_view_entry->get_visible_count()) + size_t{8u};
    }

    return {first, min(entry_list.size(), first + count)};
}

wstring file_manager_window::get_icon_request_key(const filesystem::path &path, uint32_t size, bool navigation) const
{
    return ((path.wstring() + L":") + to_wstring(size)) + (navigation ? L":navigation" : L":content");
}

string file_manager_window::get_view_mode_key(file_view_mode_t mode) const
{
    switch(mode)
    {
        case file_view_mode_t::details:
        {
            return "details";
        }

        case file_view_mode_t::list:
        {
            return "list";
        }

        case file_view_mode_t::small:
        {
            return "small";
        }

        case file_view_mode_t::medium:
        {
            return "medium";
        }

        case file_view_mode_t::large:
        {
            return "large";
        }

        case file_view_mode_t::extra_large:
        {
            return "extra_large";
        }

        case file_view_mode_t::tiles:
        {
            return "tiles";
        }

        case file_view_mode_t::content:
        {
            return "content";
        }
    }

    return "details";
}

optional<file_view_mode_t> file_manager_window::get_view_mode_from_key(const string &key) const
{
    for(uint32_t index = 0u;index < 8u;index++)
    {
        auto candidate = static_cast<file_view_mode_t>(index);

        if(get_view_mode_key(candidate) == key)
        {
            return candidate;
        }
    }

    return nullopt;
}

void file_manager_window::select_view_mode(file_view_mode_t mode)
{
    view_mode = mode;
    updating_view = true;
    combobox_view->set_selected_index(static_cast<int64_t>(mode));
    updating_view = false;
}

void file_manager_window::show_navigation_error(const u32string &text)
{
    show_messagebox(text, get_title(), messagebox_icon_t::error, *this);
}

void file_manager_window::load_configuration()
{
    filesystem::path configuration_path = executable_directory / L"file_manager.json";
    nlohmann::json configuration = nlohmann::json::object();

    if(filesystem::exists(configuration_path))
    {
        ifstream input(configuration_path, ios::binary);
        FILE_MANAGER_REQUIRE(static_cast<bool>(input), easyvrui::error_key_t::operation_failed, file_manager_support::convert_u32str_to_str(configuration_path.u32string()));
        input >> configuration;
    }

    FILE_MANAGER_REQUIRE(configuration.is_object(), easyvrui::error_key_t::property_type_mismatch, file_manager_support::convert_u32str_to_str(configuration_path.u32string()) + string(":root"));

    if(configuration.contains("view_mode"))
    {
        FILE_MANAGER_REQUIRE(configuration.at("view_mode").is_string(), easyvrui::error_key_t::property_type_mismatch, string("view_mode"));
        auto mode = get_view_mode_from_key(configuration.at("view_mode").get<string>());
        FILE_MANAGER_REQUIRE(mode.has_value(), easyvrui::error_key_t::property_type_mismatch, string("view_mode"));
        default_view_mode = *mode;
    }

    if(configuration.contains("computer_view_mode"))
    {
        FILE_MANAGER_REQUIRE(configuration.at("computer_view_mode").is_string(), easyvrui::error_key_t::property_type_mismatch, string("computer_view_mode"));
        auto mode = get_view_mode_from_key(configuration.at("computer_view_mode").get<string>());
        FILE_MANAGER_REQUIRE(mode.has_value(), easyvrui::error_key_t::property_type_mismatch, string("computer_view_mode"));
        computer_view_mode = *mode;
    }

    unordered_map<wstring, file_view_mode_t> next_folder_view_mode_map;

    if(configuration.contains("folder_view_mode_map"))
    {
        const nlohmann::json &folder_map = configuration.at("folder_view_mode_map");
        FILE_MANAGER_REQUIRE(folder_map.is_object(), easyvrui::error_key_t::property_type_mismatch, string("folder_view_mode_map"));

        for(auto iterator = folder_map.begin();iterator != folder_map.end();iterator++)
        {
            FILE_MANAGER_REQUIRE(iterator.value().is_string(), easyvrui::error_key_t::property_type_mismatch, string("folder_view_mode_map.") + iterator.key());
            auto mode = get_view_mode_from_key(iterator.value().get<string>());
            FILE_MANAGER_REQUIRE(mode.has_value(), easyvrui::error_key_t::property_type_mismatch, string("folder_view_mode_map.") + iterator.key());
            wstring path = file_manager_support::convert_u32str_to_wstr(file_manager_support::convert_str_to_u32str(iterator.key()));
            next_folder_view_mode_map.insert_or_assign(path, *mode);
        }
    }

    unordered_map<wstring, filesystem::path> next_association_map;

    if(configuration.contains("association_map"))
    {
        const nlohmann::json &entry_map = configuration.at("association_map");
        FILE_MANAGER_REQUIRE(entry_map.is_object(), easyvrui::error_key_t::property_type_mismatch, string("association_map"));

        for(auto iterator = entry_map.begin();iterator != entry_map.end();iterator++)
        {
            FILE_MANAGER_REQUIRE(iterator.value().is_string(), easyvrui::error_key_t::property_type_mismatch, string("association_map.") + iterator.key());
            wstring extension = get_lowercase_text(file_manager_support::convert_u32str_to_wstr(file_manager_support::convert_str_to_u32str(iterator.key())));
            FILE_MANAGER_REQUIRE((extension.size() >= 2u) && (extension.front() == L'.'), easyvrui::error_key_t::property_type_mismatch, string("association_map.") + iterator.key());
            filesystem::path manifest_path(file_manager_support::convert_u32str_to_wstr(file_manager_support::convert_str_to_u32str(iterator.value().get<string>())));

            if(manifest_path.is_relative())
            {
                manifest_path = executable_directory / manifest_path;
            }

            FILE_MANAGER_REQUIRE(get_lowercase_text(manifest_path.extension().wstring()) == L".easyvrui", easyvrui::error_key_t::property_type_mismatch, string("association_map.") + iterator.key());
            next_association_map[extension] = manifest_path.lexically_normal();
        }
    }

    filesystem::path designer_manifest = executable_directory / L"form_designer.easyvrui";

    if(!next_association_map.contains(L".easyvruifrm") && filesystem::is_regular_file(designer_manifest))
    {
        next_association_map.emplace(L".easyvruifrm", designer_manifest);
    }

    association_map = move(next_association_map);
    folder_view_mode_map = move(next_folder_view_mode_map);
    select_view_mode(current_directory ? (folder_view_mode_map.contains(current_directory->wstring()) ? folder_view_mode_map.at(current_directory->wstring()) : default_view_mode) : computer_view_mode);

    if(!filesystem::exists(configuration_path))
    {
        save_view_mode(false);
    }
}

void file_manager_window::save_view_mode(bool update_view)
{
    filesystem::path configuration_path = executable_directory / L"file_manager.json";
    configuration_file target(configuration_path);
    nlohmann::json configuration = nlohmann::json::object();

    if(filesystem::exists(configuration_path))
    {
        if(!update_view)
        {
            return;
        }

        ifstream input(configuration_path, ios::binary);
        FILE_MANAGER_REQUIRE(static_cast<bool>(input), easyvrui::error_key_t::operation_failed, file_manager_support::convert_u32str_to_str(configuration_path.u32string()));
        input >> configuration;
    }

    FILE_MANAGER_REQUIRE(configuration.is_object(), easyvrui::error_key_t::property_type_mismatch, file_manager_support::convert_u32str_to_str(configuration_path.u32string()) + string(":root"));

    if(!configuration.contains("association_map"))
    {
        configuration["association_map"] = nlohmann::json::object();
    }

    filesystem::path designer_manifest = executable_directory / L"form_designer.easyvrui";

    if(!configuration.at("association_map").contains(".easyvruifrm") && filesystem::is_regular_file(designer_manifest))
    {
        configuration["association_map"][".easyvruifrm"] = "form_designer.easyvrui";
    }

    if(!configuration.contains("view_mode"))
    {
        configuration["view_mode"] = get_view_mode_key(default_view_mode);
    }

    if(!configuration.contains("folder_view_mode_map"))
    {
        configuration["folder_view_mode_map"] = nlohmann::json::object();
    }

    if(!configuration.contains("computer_view_mode") || (update_view && !current_directory))
    {
        configuration["computer_view_mode"] = get_view_mode_key(computer_view_mode);
    }

    if(update_view && current_directory)
    {
        configuration["folder_view_mode_map"][file_manager_support::convert_u32str_to_str(current_directory->u32string())] = get_view_mode_key(view_mode);
    }

    target.replace_file(configuration.dump(4) + '\n');
}

void file_manager_window::populate_navigation()
{
    navigation_list.clear();
    entry_t computer;
    computer.display_name = language.get_text("computer");
    navigation_list.push_back(move(computer));

    for(const drive_entry_t &drive : drive_entry_list)
    {
        entry_t entry;
        entry.path = drive.path;
        entry.display_name = get_drive_text(drive);
        entry.directory = true;
        navigation_list.push_back(move(entry));
    }

    if(current_directory)
    {
        vector<filesystem::path> ancestor_list;
        filesystem::path ancestor = *current_directory;

        while(!ancestor.empty() && (ancestor != ancestor.root_path()))
        {
            ancestor_list.push_back(ancestor);
            ancestor = ancestor.parent_path();
        }

        reverse(ancestor_list.begin(), ancestor_list.end());

        for(const filesystem::path &path : ancestor_list)
        {
            entry_t entry;
            entry.path = path;
            entry.display_name = get_path_text(path.filename());
            entry.directory = true;
            navigation_list.push_back(move(entry));
        }
    }

    vector<shared_ptr<listview_item>> row_list;
    row_list.reserve(navigation_list.size());

    for(size_t index = 0u;index < navigation_list.size();index++)
    {
        const entry_t &entry = navigation_list[index];
        bool drive = entry.path.empty() || (entry.path == entry.path.root_path());
        row_list.push_back(make_shared<listview_item>(vector<u32string>{entry.display_name}, get_display_icon(entry, 24u, drive), get_path_text(entry.path)));
    }

    updating_navigation = true;
    listview_navigation->set_selected_index(-1);
    listview_navigation->get_item_list().assign(move(row_list));
    updating_navigation = false;
}

void file_manager_window::populate_content()
{
    vector<shared_ptr<listview_item>> row_list;
    vector<icon_view_item_t> item_list;
    row_list.reserve(entry_list.size());
    item_list.reserve(entry_list.size());
    const auto &previous = listview_entry->get_item_list();
    auto [first, end] = get_visible_entry_range();
    uint32_t icon_size = get_icon_size();

    for(size_t index = 0u;index < entry_list.size();index++)
    {
        const entry_t &entry = entry_list[index];
        u32string size = entry.directory ? u32string{} : get_size_text(entry.size_byte_count);
        shared_ptr<const drawing_image> file_icon = ((index >= first) && (index < end)) ? get_display_icon(entry, icon_size, !current_directory) : entry.icon;
        auto cell_list = current_directory ? vector<u32string>{entry.display_name, entry.type_name, size, entry.modified} : vector<u32string>{entry.display_name, entry.type_name, entry.capacity_available ? get_size_text(entry.total_byte_count) : u32string{}, entry.capacity_available ? get_size_text(entry.free_byte_count) : u32string{}};
        auto path_tag = get_path_text(entry.path);
        auto row = (index < previous.get_size()) ? previous[index] : shared_ptr<listview_item>{};

        if(row && (row->get_tag() == path_tag))
        {
            row->get_cell_list().assign(move(cell_list));
            row->set_icon(file_icon);
        }
        else
        {
            row = make_shared<listview_item>(move(cell_list), file_icon, move(path_tag));
        }

        row_list.push_back(move(row));
        item_list.push_back(icon_view_item_t{static_cast<uint64_t>(index) + 1u, entry.display_name, entry.type_name, entry.detail, file_icon, entry.total_byte_count, entry.free_byte_count, entry.capacity_available, !current_directory.has_value(), entry.path});
    }

    listview_entry->get_item_list().assign(move(row_list));
    icon_view_entry->set_item_list(move(item_list));
    update_action_button_state();
}

void file_manager_window::apply_view_mode()
{
    int64_t selected = listview_entry->get_visible() ? listview_entry->get_selected_index() : icon_view_entry->get_selected_index();
    bool tabular = (view_mode == file_view_mode_t::details) || (view_mode == file_view_mode_t::list);
    listview_entry->set_visible(tabular);
    icon_view_entry->set_visible(!tabular);
    icon_view_entry->set_mode(view_mode);

    if(view_mode == file_view_mode_t::list)
    {
        listview_entry->get_column_list().assign({make_shared<listview_column>(language.get_text("column_name"), 880u)});
        listview_entry->set_header_height(0u);
    }
    else if(!current_directory)
    {
        listview_entry->get_column_list().assign({make_shared<listview_column>(language.get_text("column_name"), 420u), make_shared<listview_column>(language.get_text("column_type"), 174u), make_shared<listview_column>(language.get_text("column_total_size"), 116u), make_shared<listview_column>(language.get_text("column_free_space"), 190u)});
        listview_entry->set_header_height(detail_header_height);
    }
    else
    {
        listview_entry->get_column_list().assign({make_shared<listview_column>(language.get_text("column_name"), 420u), make_shared<listview_column>(language.get_text("column_type"), 174u), make_shared<listview_column>(language.get_text("column_size"), 116u), make_shared<listview_column>(language.get_text("column_modified"), 190u)});
        listview_entry->set_header_height(detail_header_height);
    }

    for(size_t index : loaded_icon_index_set)
    {
        if(index < entry_list.size())
        {
            entry_list[index].icon.reset();
        }
    }

    loaded_icon_index_set.clear();
    requested_icon_set.clear();
    populate_content();

    if((selected < 0) || (static_cast<size_t>(selected) >= entry_list.size()))
    {
        selected = -1;
    }

    listview_entry->set_selected_index(selected);
    icon_view_entry->set_selected_index(selected);
    content_refresh_pending = false;
    request_visible_icon();
}

void file_manager_window::show_computer()
{
    bool preserve = !current_directory;
    int64_t selected = listview_entry->get_visible() ? listview_entry->get_selected_index() : icon_view_entry->get_selected_index();
    optional<filesystem::path> selected_path;

    if((preserve && (selected >= 0)) && (static_cast<size_t>(selected) < entry_list.size()))
    {
        selected_path = entry_list[static_cast<size_t>(selected)].path;
    }

    auto next_drive = drive_management::get_drive_list();

    for(auto &drive : next_drive)
    {
        auto previous = ranges::find(drive_entry_list, drive.path, &drive_entry_t::path);

        if(previous != drive_entry_list.end())
        {
            bool pending = drive.volume_pending;
            auto type = drive.type;
            drive = *previous;
            drive.volume_pending = pending;
            drive.type = type;
        }
    }

    auto previous_entry = move(entry_list);
    drive_entry_list = move(next_drive);
    entry_list.clear();
    entry_list.reserve(drive_entry_list.size());

    for(const drive_entry_t &drive : drive_entry_list)
    {
        entry_t entry;
        entry.path = drive.path;
        entry.display_name = get_drive_text(drive);
        entry.type_name = get_drive_type_text(drive);
        entry.directory = true;
        entry.total_byte_count = drive.total_byte_count;
        entry.free_byte_count = drive.free_byte_count;
        entry.capacity_available = drive.capacity_available;

        if(preserve)
        {
            auto previous = ranges::find(previous_entry, entry.path, &entry_t::path);

            if(previous != previous_entry.end())
            {
                entry.icon = previous->icon;
            }
        }

        if(drive.capacity_available)
        {
            entry.detail = language.get_text("drive_capacity", {file_manager_support::convert_wstr_to_u32str(drive_management::get_byte_count_text(drive.free_byte_count)), file_manager_support::convert_wstr_to_u32str(drive_management::get_byte_count_text(drive.total_byte_count))});
        }

        entry_list.push_back(move(entry));
    }

    current_directory.reset();
    scan_inflight = false;
    scan_refresh_pending = false;

    if(watcher)
    {
        watch_revision = watcher->set_directory(nullopt);
    }

    select_view_mode(computer_view_mode);
    generation++;
    active_scan_generation.store(generation);
    loaded_icon_index_set.clear();
    requested_icon_set.clear();
    {
        lock_guard guard(shell_lock);
        shell_request_list.clear();
        volume_request_list.clear();
        volume_query_set.clear();
        shell_result_list.clear();
    }
    {
        lock_guard guard(scan_lock);
        pending_scan.reset();
        completed_scan.reset();
    }

    listview_entry->set_selected_index(-1);
    icon_view_entry->set_selected_index(-1);
    address_bar->set_directory({});
    set_title(language.get_text("title", {language.get_text("computer")}));
    populate_navigation();
    apply_view_mode();
    int64_t restored = -1;

    if(selected_path)
    {
        auto found = ranges::find(entry_list, *selected_path, &entry_t::path);

        if(found != entry_list.end())
        {
            restored = static_cast<int64_t>(distance(entry_list.begin(), found));
        }
    }

    listview_entry->set_selected_index(restored);
    icon_view_entry->set_selected_index(restored);
    refresh_pending_drive_volume();
}

bool file_manager_window::show_directory(const filesystem::path &path)
{
    error_code operation_error;
    bool server = easyvrui::shell_management::is_server_root(path);
    auto normalized_path = easyvrui::shell_management::get_absolute_navigation_path(path, operation_error);

    if(operation_error)
    {
        show_navigation_error(language.get_text("directory_error", {get_user_error_message(operation_error)}));
        return false;
    }

    if((!server && !normalized_path.has_filename()) && normalized_path.has_relative_path())
    {
        normalized_path = normalized_path.parent_path();
    }

    current_directory = normalized_path;
    scan_inflight = true;
    scan_refresh_pending = false;

    if(watcher)
    {
        watch_revision = watcher->set_directory(server ? optional<filesystem::path>{} : current_directory);
    }

    auto saved_mode = folder_view_mode_map.find(normalized_path.wstring());
    select_view_mode((saved_mode == folder_view_mode_map.end()) ? default_view_mode : saved_mode->second);
    entry_list.clear();
    generation++;
    active_scan_generation.store(generation);
    loaded_icon_index_set.clear();
    requested_icon_set.clear();
    {
        lock_guard guard(shell_lock);
        shell_request_list.clear();
        volume_request_list.clear();
        volume_query_set.clear();
        shell_result_list.clear();
    }

    listview_entry->set_selected_index(-1);
    icon_view_entry->set_selected_index(-1);
    address_bar->set_directory(normalized_path);
    set_title(language.get_text("title", {get_path_text(normalized_path)}));
    populate_navigation();
    apply_view_mode();
    {
        lock_guard guard(scan_lock);
        pending_scan = scan_request_t{generation, normalized_path};
        completed_scan.reset();
    }

    scan_condition.notify_one();
    return true;
}

void file_manager_window::refresh_location()
{
    if(current_directory)
    {
        show_directory(*current_directory);
    }
    else
    {
        show_computer();
    }
}

bool file_manager_window::open_path(const filesystem::path &path, bool run_as_administrator)
{
    try
    {
        if(!administrator && (run_as_administrator || get_system_path_requires_administrator(path)))
        {
            show_navigation_error(language.get_text("administrator_required"));
            return false;
        }

        if(get_lowercase_text(path.extension().wstring()) == L".easyvrui")
        {
            launch_application(path, {}, run_as_administrator);
            return true;
        }

        auto association = association_map.find(get_lowercase_text(path.extension().wstring()));

        if(run_as_administrator || (association == association_map.end()))
        {
            open_system_path(path, run_as_administrator);
        }
        else
        {
            if(!administrator && read_application_entry(association->second).run_as_administrator)
            {
                show_navigation_error(language.get_text("administrator_required"));
                return false;
            }

            launch_application(association->second, {get_path_text(filesystem::absolute(path))});
        }

        return true;
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("open_failed", {get_user_error_message(operation_error)}));
        return false;
    }
}

bool file_manager_window::open_entry(const entry_t &entry, bool run_as_administrator)
{
    if(entry.directory)
    {
        return !run_as_administrator && show_directory(entry.path);
    }

    return open_path(entry.path, run_as_administrator);
}

const file_manager_window::entry_t *file_manager_window::get_selected_entry() const
{
    int64_t selected_index = ((view_mode == file_view_mode_t::details) || (view_mode == file_view_mode_t::list)) ? listview_entry->get_selected_index() : icon_view_entry->get_selected_index();
    return ((selected_index >= 0) && (static_cast<size_t>(selected_index) < entry_list.size())) ? &entry_list[static_cast<size_t>(selected_index)] : nullptr;
}

bool file_manager_window::is_administrator_launchable(const entry_t &entry) const
{
    static constexpr array<wstring_view, 7u> EXTENSION_LIST{L".easyvrui", L".exe", L".bat", L".cmd", L".lnk", L".com", L".msi"};
    auto extension = get_lowercase_text(entry.path.extension().wstring());
    return !entry.directory && (ranges::find(EXTENSION_LIST, wstring_view(extension)) != EXTENSION_LIST.end());
}

void file_manager_window::update_action_button_state()
{
    auto entry = get_selected_entry();
    button_open->set_enabled(entry != nullptr);
    button_run_as_administrator->set_enabled((administrator && entry) && is_administrator_launchable(*entry));
}

void file_manager_window::open_selected_entry(bool run_as_administrator)
{
    auto entry = get_selected_entry();

    if(!entry || (run_as_administrator && !is_administrator_launchable(*entry)))
    {
        return;
    }

    open_entry(*entry, run_as_administrator);
}

void file_manager_window::queue_shell_request(size_t index, bool navigation)
{
    const vector<entry_t> &source = navigation ? navigation_list : entry_list;

    if(index >= source.size())
    {
        return;
    }

    const filesystem::path &path = source[index].path;

    if(path.empty())
    {
        return;
    }

    uint32_t size = navigation ? 24u : (get_icon_size());
    wstring key = get_icon_request_key(path, size, navigation);

    if(!requested_icon_set.insert(key).second)
    {
        return;
    }

    shell_request_t request{generation, index, size, navigation, path, false, source[index].directory, volume_revision};

    if(auto cached = shell.get_cached_item_info(path, size))
    {
        lock_guard guard(shell_lock);
        shell_result_list.push_back(shell_result_t{move(request), move(*cached)});
        return;
    }
    {
        lock_guard guard(shell_lock);

        if(navigation)
        {
            auto drive = ranges::find(drive_entry_list, path, &drive_entry_t::path);

            if((drive != drive_entry_list.end()) && (drive->type == drive_type_t::local))
            {
                shell_request_list.push_front(move(request));
            }
            else
            {
                shell_request_list.push_back(move(request));
            }
        }
        else
        {
            auto first_navigation = find_if(shell_request_list.begin(), shell_request_list.end(), [](const shell_request_t &queued)
            {
                return queued.navigation;
            });

            shell_request_list.insert(first_navigation, move(request));
        }
    }

    shell_condition.notify_one();
}

void file_manager_window::request_visible_icon()
{
    auto [first, end] = get_visible_entry_range();
    bool released = false;

    for(auto iterator = loaded_icon_index_set.begin();iterator != loaded_icon_index_set.end();)
    {
        size_t index = *iterator;

        if((index >= first) && (index < end))
        {
            iterator++;
            continue;
        }

        if(index < entry_list.size())
        {
            entry_list[index].icon.reset();
            requested_icon_set.erase(get_icon_request_key(entry_list[index].path, get_icon_size(), false));
            released = true;
        }

        iterator = loaded_icon_index_set.erase(iterator);
    }

    if(released)
    {
        populate_content();
        content_refresh_pending = false;
    }

    auto navigation_cell = listview_access::get_visible_item(*listview_navigation);
    size_t first_navigation = max(size_t{1u}, navigation_cell.value_or(1u));
    size_t navigation_count = static_cast<size_t>(listview_navigation->get_rect().height / listview_navigation->get_row_height()) + size_t{2u};
    size_t end_navigation = min(navigation_list.size(), first_navigation + navigation_count);
    uint32_t content_icon_size = get_icon_size();
    {
        lock_guard guard(shell_lock);

        erase_if(shell_request_list, [&](const shell_request_t &request)
        {
            if(request.volume)
            {
                return request.generation != generation;
            }

            bool visible = request.navigation ? ((request.index >= first_navigation) && (request.index < end_navigation)) : (((request.index >= first) && (request.index < end)) && (request.size == content_icon_size));
            bool stale = (request.generation != generation) || !visible;

            if(stale)
            {
                requested_icon_set.erase(get_icon_request_key(request.path, request.size, request.navigation));
            }

            return stale;
        });
    }

    for(size_t index = first;index < end;index++)
    {
        queue_shell_request(index, false);
    }

    for(size_t index = first_navigation;index < end_navigation;index++)
    {
        queue_shell_request(index, true);
    }
}

void file_manager_window::process_shell_request(stop_token stop)
{
    while(!stop.stop_requested())
    {
        shell_request_t request;
        {
            unique_lock guard(shell_lock);

            shell_condition.wait(guard, stop, [this]()
            {
                return !shell_request_list.empty();
            });

            if(stop.stop_requested())
            {
                return;
            }

            request = move(shell_request_list.front());
            shell_request_list.pop_front();
        }

        if(request.generation != active_scan_generation.load())
        {
            continue;
        }

        try
        {
            shell_result_t result;
            result.request = request;

            if(request.volume)
            {
                drive_entry_t drive;
                drive.path = request.path;
                drive_management::refresh_drive_volume(drive, stop);
                result.drive = move(drive);
            }
            else
            {
                result.info = shell.get_item_info(request.path, request.size, request.directory);
            }
            {
                lock_guard guard(shell_lock);
                shell_result_list.push_back(move(result));
            }

            dispatch_pending_result();
        }
        catch(const exception &)
        {
        }
    }
}

void file_manager_window::dispatch_pending_result()
{
    if(result_callback_queued.exchange(true))
    {
        return;
    }

    begin_invoke([this, token = update_token]()
    {
        result_callback_queued.store(false);

        if(!token.expired() && !get_closed())
        {
            poll_shell_result();
        }
    });
}

void file_manager_window::process_volume_request(stop_token stop)
{
    drive_management::prepare_volume_worker(stop);

    while(!stop.stop_requested())
    {
        shell_request_t request;
        {
            unique_lock guard(shell_lock);

            volume_condition.wait(guard, stop, [this]()
            {
                return !volume_request_list.empty();
            });

            if(stop.stop_requested())
            {
                return;
            }

            request = move(volume_request_list.front());
            volume_request_list.pop_front();
        }

        if(request.generation != active_scan_generation.load())
        {
            continue;
        }

        try
        {
            drive_entry_t drive;
            drive.path = request.path;
            drive_management::refresh_drive_volume(drive, stop);
            {
                lock_guard guard(shell_lock);
                shell_result_t result;
                result.request = request;
                result.drive = move(drive);
                shell_result_list.push_back(move(result));
            }

            dispatch_pending_result();
        }
        catch(const exception &)
        {
            shell_result_t result;
            result.request = request;
            result.drive = drive_entry_t{};
            result.drive->path = request.path;
            {
                lock_guard guard(shell_lock);
                shell_result_list.push_back(move(result));
            }

            dispatch_pending_result();
        }
    }
}

void file_manager_window::queue_watch_change(const filesystem_change_t &change)
{
    {
        lock_guard guard(watch_lock);

        if(change.computer)
        {
            pending_computer_change = true;
        }
        else if(!pending_directory_change || (change.revision >= pending_directory_change->revision))
        {
            pending_directory_change = change;
        }

        if(watch_callback_queued)
        {
            return;
        }

        watch_callback_queued = true;
    }

    begin_invoke([this, token = update_token]()
    {
        if(!token.expired() && !get_closed())
        {
            apply_watch_change();
        }
    });
}

void file_manager_window::apply_watch_change()
{
    bool computer = false;
    optional<filesystem_change_t> change;
    {
        lock_guard guard(watch_lock);
        computer = exchange(pending_computer_change, false);
        change.swap(pending_directory_change);
        watch_callback_queued = false;
    }

    try
    {
        if(computer)
        {
            refresh_computer_metadata();
        }

        if((change && current_directory) && ((change->revision == watch_revision) && (change->directory == current_directory)))
        {
            request_directory_refresh();
        }
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("refresh_failed", {get_user_error_message(operation_error)}));
    }
}

void file_manager_window::request_directory_refresh()
{
    if(!current_directory)
    {
        return;
    }

    if(scan_inflight)
    {
        scan_refresh_pending = true;
        return;
    }

    generation++;
    active_scan_generation.store(generation);
    requested_icon_set.clear();
    scan_inflight = true;
    {
        lock_guard guard(scan_lock);
        pending_scan = scan_request_t{generation, *current_directory};
    }

    scan_condition.notify_one();
}

void file_manager_window::refresh_computer_metadata()
{
    invalidate_drive_volume();
    shell.clear_item_cache();
    auto drive_list = drive_management::get_drive_list();

    if(!current_directory)
    {
        bool unchanged = (drive_list.size() == drive_entry_list.size()) && equal(drive_list.begin(), drive_list.end(), drive_entry_list.begin(), [](const drive_entry_t &fresh, const drive_entry_t &previous)
        {
            return (fresh.path == previous.path) && (fresh.type == previous.type);
        });

        if(unchanged)
        {
            refresh_pending_drive_volume();
            requested_icon_set.clear();
            request_visible_icon();
        }
        else
        {
            show_computer();
        }

        return;
    }

    for(auto &drive : drive_list)
    {
        auto previous = ranges::find(drive_entry_list, drive.path, &drive_entry_t::path);

        if(previous != drive_entry_list.end())
        {
            bool pending = drive.volume_pending;
            auto type = drive.type;
            drive = *previous;
            drive.volume_pending = pending;
            drive.type = type;
        }
    }

    drive_entry_list = move(drive_list);
    requested_icon_set.clear();
    populate_navigation();
    request_visible_icon();
}

void file_manager_window::process_scan_request(stop_token stop)
{
    while(!stop.stop_requested())
    {
        scan_request_t request;
        {
            unique_lock guard(scan_lock);

            scan_condition.wait(guard, stop, [this]()
            {
                return pending_scan.has_value();
            });

            if(stop.stop_requested())
            {
                return;
            }

            request = move(*pending_scan);
            pending_scan.reset();
        }

        scan_result_t result;
        result.request = request;

        try
        {
            if(request.address)
            {
                error_code operation_error;

                if(easyvrui::shell_management::is_server_root(request.path))
                {
                    result.opened = true;
                }
                else
                {
                    auto status = filesystem::status(request.path, operation_error);
                    result.file = filesystem::is_regular_file(status);
                    result.opened = result.file || filesystem::is_directory(status);

                    if(operation_error)
                    {
                        result.error = get_user_error_message(operation_error);
                    }
                }
            }
            else if(easyvrui::shell_management::is_server_root(request.path))
            {
                auto canceled = [&]()
                {
                    return stop.stop_requested() || (active_scan_generation.load() != request.generation);
                };

                for(auto &path : easyvrui::shell_management::get_server_share_list(request.path, canceled))
                {
                    entry_t entry;
                    entry.path = move(path);
                    entry.directory = true;
                    entry.display_name = get_path_text(entry.path.filename());
                    entry.type_name = language.get_text("folder");
                    result.entry_list.push_back(move(entry));
                }

                result.opened = true;
            }
            else
            {
                error_code operation_error;
                auto visibility = shell.get_visibility_setting();
                filesystem::directory_iterator iterator(request.path, operation_error);

                if(!operation_error)
                {
                    result.opened = true;

                    for(;iterator != filesystem::directory_iterator{};iterator.increment(operation_error))
                    {
                        if((stop.stop_requested() || (active_scan_generation.load() != request.generation)) || operation_error)
                        {
                            break;
                        }

                        const filesystem::directory_entry &item = *iterator;

                        if(!shell.is_path_visible(item.path(), visibility))
                        {
                            continue;
                        }

                        error_code type_error;
                        bool directory = item.is_directory(type_error);

                        if(type_error)
                        {
                            continue;
                        }

                        entry_t entry;
                        entry.path = item.path();
                        entry.display_name = get_path_text(entry.path.filename());
                        entry.directory = directory;
                        entry.type_name = directory ? language.get_text("folder") : get_path_text(entry.path.extension());
                        entry.modified = get_modified_text(entry.path);

                        if(!directory)
                        {
                            entry.size_byte_count = item.file_size(type_error);

                            if(type_error)
                            {
                                entry.size_byte_count = 0u;
                            }

                            entry.detail = get_size_text(entry.size_byte_count);
                        }

                        result.entry_list.push_back(move(entry));
                    }
                }

                if(operation_error)
                {
                    result.error = get_user_error_message(operation_error);
                }
            }

            if(stop.stop_requested() || (active_scan_generation.load() != request.generation))
            {
                continue;
            }

            sort(result.entry_list.begin(), result.entry_list.end(), [this](const entry_t &left, const entry_t &right)
            {
                if(left.directory != right.directory)
                {
                    return left.directory;
                }

                return get_lowercase_text(left.path.filename().wstring()) < get_lowercase_text(right.path.filename().wstring());
            });
        }
        catch(const exception &operation_error)
        {
            result.error = get_user_error_message(operation_error);
        }

        if(stop.stop_requested() || (active_scan_generation.load() != request.generation))
        {
            continue;
        }
        {
            lock_guard guard(scan_lock);
            completed_scan = move(result);
        }

        dispatch_pending_result();
    }
}

void file_manager_window::apply_scan_result()
{
    optional<scan_result_t> result;
    {
        lock_guard guard(scan_lock);
        result.swap(completed_scan);
    }

    if(!result || (result->request.generation != generation))
    {
        return;
    }

    scan_inflight = false;

    if(result->request.address)
    {
        if(result->file)
        {
            open_path(result->request.path);
        }
        else if(result->opened)
        {
            show_directory(result->request.path);
        }
        else
        {
            show_navigation_error(result->error.empty() ? language.get_text("directory_unavailable") : language.get_text("directory_error", {result->error}));
        }

        if(scan_refresh_pending)
        {
            scan_refresh_pending = false;
            request_directory_refresh();
        }

        return;
    }

    if(!current_directory || (result->request.path != (*current_directory)))
    {
        return;
    }

    bool unchanged = (result->entry_list.size() == entry_list.size()) && equal(result->entry_list.begin(), result->entry_list.end(), entry_list.begin(), [](const entry_t &fresh, const entry_t &previous)
    {
        return ((fresh.path == previous.path) && (fresh.directory == previous.directory)) && ((fresh.size_byte_count == previous.size_byte_count) && (fresh.modified == previous.modified));
    });

    if(!unchanged)
    {
        int64_t selected = listview_entry->get_visible() ? listview_entry->get_selected_index() : icon_view_entry->get_selected_index();
        optional<filesystem::path> selected_path;

        if((selected >= 0) && (static_cast<size_t>(selected) < entry_list.size()))
        {
            selected_path = entry_list[static_cast<size_t>(selected)].path;
        }

        unordered_map<filesystem::path, const entry_t *> previous_map;
        previous_map.reserve(entry_list.size());

        for(const auto &entry : entry_list)
        {
            previous_map.emplace(entry.path, &entry);
        }

        for(auto &fresh : result->entry_list)
        {
            auto found = previous_map.find(fresh.path);

            if(found != previous_map.end())
            {
                const auto &previous = *found->second;

                if((fresh.directory == previous.directory) && ((fresh.size_byte_count == previous.size_byte_count) && (fresh.modified == previous.modified)))
                {
                    fresh.display_name = previous.display_name;
                    fresh.type_name = previous.type_name;
                    fresh.icon = previous.icon;
                }
            }
        }

        entry_list = move(result->entry_list);
        loaded_icon_index_set.clear();

        for(size_t index = 0u;index < entry_list.size();index++)
        {
            if(entry_list[index].icon)
            {
                loaded_icon_index_set.insert(index);
            }
        }

        requested_icon_set.clear();
        populate_content();
        int64_t restored = -1;

        if(selected_path)
        {
            auto found = ranges::find(entry_list, *selected_path, &entry_t::path);

            if(found != entry_list.end())
            {
                restored = static_cast<int64_t>(distance(entry_list.begin(), found));
            }
        }

        listview_entry->set_selected_index(restored);
        icon_view_entry->set_selected_index(restored);
    }

    if(!result->error.empty())
    {
        show_navigation_error(language.get_text(result->opened ? "directory_partial" : "directory_open_error", {result->error}));
    }

    request_visible_icon();

    if(scan_refresh_pending)
    {
        scan_refresh_pending = false;
        request_directory_refresh();
    }
}

void file_manager_window::apply_shell_result()
{
    vector<shell_result_t> result_list;
    {
        lock_guard guard(shell_lock);
        result_list.swap(shell_result_list);
    }

    bool navigation_changed = false;
    bool content_changed = false;

    for(shell_result_t &result : result_list)
    {
        shell_request_t &request = result.request;

        if(request.volume)
        {
            if((((request.generation != generation) || (request.volume_revision != volume_revision)) || !result.drive) || (request.index >= drive_entry_list.size()))
            {
                continue;
            }

            auto &drive = drive_entry_list[request.index];

            if(drive.path != request.path)
            {
                continue;
            }

            volume_query_set.erase(drive.path);

            if(!result.drive->volume_query_completed)
            {
                continue;
            }

            bool volume_changed = ((drive.label != result.drive->label) || (drive.total_byte_count != result.drive->total_byte_count)) || ((drive.free_byte_count != result.drive->free_byte_count) || (drive.capacity_available != result.drive->capacity_available));
            drive.label = move(result.drive->label);
            drive.total_byte_count = result.drive->total_byte_count;
            drive.free_byte_count = result.drive->free_byte_count;
            drive.capacity_available = result.drive->capacity_available;

            if(!volume_changed)
            {
                continue;
            }

            for(auto &entry : navigation_list)
            {
                if(entry.path == drive.path)
                {
                    entry.display_name = get_drive_text(drive);
                    navigation_changed = true;
                }
            }

            if((!current_directory && (request.index < entry_list.size())) && (entry_list[request.index].path == request.path))
            {
                auto &entry = entry_list[request.index];
                entry.display_name = get_drive_text(drive);
                entry.total_byte_count = drive.total_byte_count;
                entry.free_byte_count = drive.free_byte_count;
                entry.capacity_available = drive.capacity_available;
                entry.detail = drive.capacity_available ? language.get_text("drive_capacity", {get_size_text(drive.free_byte_count), get_size_text(drive.total_byte_count)}) : u32string{};
                content_changed = true;
            }

            continue;
        }

        vector<entry_t> &target_list = request.navigation ? navigation_list : entry_list;

        if(((request.generation != generation) || (request.index >= target_list.size())) || (target_list[request.index].path != request.path))
        {
            continue;
        }

        if(!request.navigation && (request.size != (get_icon_size())))
        {
            continue;
        }

        if(!request.navigation)
        {
            auto [first, end] = get_visible_entry_range();

            if((request.index < first) || (request.index >= end))
            {
                requested_icon_set.erase(get_icon_request_key(request.path, request.size, false));
                continue;
            }
        }

        entry_t &entry = target_list[request.index];
        auto previous_name = entry.display_name;
        auto previous_type = entry.type_name;
        auto previous_icon = entry.icon;

        if(request.path == request.path.root_path())
        {
            if(request.volume_revision != volume_revision)
            {
                continue;
            }

            auto drive = ranges::find(drive_entry_list, request.path, &drive_entry_t::path);

            if(drive != drive_entry_list.end())
            {
                drive->display_name = get_display_text(result.info.display_name);
                drive->network_target = result.info.network_target;
                drive->type = result.info.network_target.empty() ? drive->type : drive_type_t::network;
                entry.display_name = get_drive_text(*drive);
            }
        }
        else if(!result.info.display_name.empty())
        {
            entry.display_name = get_display_text(result.info.display_name);
        }

        if(!result.info.type_name.empty())
        {
            entry.type_name = get_display_text(result.info.type_name);
        }

        entry.icon = move(result.info.icon);

        if(!request.navigation && entry.icon)
        {
            loaded_icon_index_set.insert(request.index);
        }

        bool same_icon = previous_icon == entry.icon;

        if(!same_icon && (previous_icon && entry.icon))
        {
            same_icon = ((previous_icon->get_width() == entry.icon->get_width()) && (previous_icon->get_height() == entry.icon->get_height())) && (previous_icon->get_pixel_data() == entry.icon->get_pixel_data());
        }

        if(same_icon && ((previous_name == entry.display_name) && (previous_type == entry.type_name)))
        {
            entry.icon = move(previous_icon);
            continue;
        }

        navigation_changed |= request.navigation;
        content_changed |= !request.navigation;
    }

    if(navigation_changed)
    {
        auto &row_list = listview_navigation->get_item_list();
        size_t count = min(row_list.get_size(), navigation_list.size());

        for(size_t index = 0u;index < count;index++)
        {
            const entry_t &entry = navigation_list[index];
            bool drive = entry.path.empty() || (entry.path == entry.path.root_path());
            row_list[index]->get_cell_list().set_cell(0u, entry.display_name);
            row_list[index]->set_icon(get_display_icon(entry, 24u, drive));
        }
    }

    content_refresh_pending |= content_changed;

    if(content_refresh_pending && (!current_directory || ((chrono::steady_clock::now() - last_content_click) >= DOUBLE_CLICK_INTERVAL)))
    {
        populate_content();
        content_refresh_pending = false;
    }
}

void file_manager_window::refresh_pending_drive_volume()
{
    lock_guard guard(shell_lock);

    for(bool local : {true, false})
    {
        for(size_t index = 0u;index < drive_entry_list.size();index++)
        {
            auto &drive = drive_entry_list[index];

            if((drive.volume_pending && ((drive.type == drive_type_t::local) == local)) && volume_query_set.insert(drive.path).second)
            {
                drive.volume_pending = false;
                volume_request_list.push_back(shell_request_t{generation, index, 0u, false, drive.path, true, false, volume_revision});
            }
        }
    }

    if(!volume_request_list.empty())
    {
        volume_condition.notify_all();
    }
}

void file_manager_window::invalidate_drive_volume()
{
    drive_management::invalidate_volume_cache();
    volume_revision++;

    for(auto &drive : drive_entry_list)
    {
        drive.volume_pending = true;
    }

    lock_guard guard(shell_lock);
    volume_request_list.clear();
    volume_query_set.clear();
}

void file_manager_window::poll_shell_result()
{
    if(get_closed())
    {
        return;
    }

    apply_scan_result();
    apply_shell_result();
    refresh_pending_drive_volume();
    request_visible_icon();
}

void file_manager_window::button_computer_click(event_args_t &)
{
    try
    {
        show_computer();
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("drive_list_failed", {get_user_error_message(operation_error)}));
    }
}

void file_manager_window::button_up_click(event_args_t &event)
{
    if(!current_directory)
    {
        return;
    }

    try
    {
        filesystem::path parent_path = current_directory->parent_path();

        if(parent_path.empty() || (parent_path == (*current_directory)))
        {
            button_computer_click(event);
        }
        else
        {
            show_directory(parent_path);
        }
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("navigation_failed", {get_user_error_message(operation_error)}));
    }
}

bool file_manager_window::navigate_to_address(const u32string &location)
{
    try
    {
        if(location.empty() || (location == language.get_text("computer")))
        {
            show_computer();
            return true;
        }

        if(location.find(U'\0') != u32string::npos)
        {
            show_navigation_error(language.get_text("directory_unavailable"));
            return false;
        }

        filesystem::path path(file_manager_support::convert_u32str_to_wstr(location));
        bool server = easyvrui::shell_management::is_server_root(path);

        if((!server && path.is_relative()) && current_directory)
        {
            path = (*current_directory) / path;
        }

        generation++;
        active_scan_generation.store(generation);
        scan_inflight = true;
        {
            lock_guard guard(scan_lock);
            pending_scan = scan_request_t{generation, move(path), true};
            completed_scan.reset();
        }

        scan_condition.notify_one();
        return true;
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("navigation_failed", {get_user_error_message(operation_error)}));
        return false;
    }
}

void file_manager_window::button_go_click(event_args_t &)
{
    auto pending = exchange(pending_go_address, nullopt);

    if(pending)
    {
        navigate_to_address(*pending);
    }
    else
    {
        address_bar->submit_address();
    }
}

void file_manager_window::button_open_click(event_args_t &)
{
    open_selected_entry();
}

void file_manager_window::button_run_as_administrator_click(event_args_t &)
{
    open_selected_entry(true);
}

void file_manager_window::button_refresh_click(event_args_t &)
{
    try
    {
        refresh_system_icon_cache();
        shell.clear_item_cache();
        invalidate_drive_volume();
        load_configuration();
        refresh_location();
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("refresh_failed", {get_user_error_message(operation_error)}));
    }
}

void file_manager_window::combobox_view_selection_changed(event_args_t &)
{
    if(updating_view)
    {
        return;
    }

    int64_t index = combobox_view->get_selected_index();

    if((index < 0) || (index >= 8))
    {
        return;
    }

    view_mode = static_cast<file_view_mode_t>(index);

    if(current_directory)
    {
        folder_view_mode_map.insert_or_assign(current_directory->wstring(), view_mode);
    }
    else
    {
        computer_view_mode = view_mode;
    }

    apply_view_mode();

    try
    {
        save_view_mode(true);
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("configuration_warning", {get_user_error_message(operation_error)}));
    }
}

void file_manager_window::listview_navigation_selection_changed(event_args_t &)
{
    if(updating_navigation)
    {
        return;
    }

    int64_t index = listview_navigation->get_selected_index();

    if((index < 0) || (static_cast<size_t>(index) >= navigation_list.size()))
    {
        return;
    }

    try
    {
        filesystem::path path = navigation_list[static_cast<size_t>(index)].path;

        if(path.empty())
        {
            show_computer();
        }
        else
        {
            show_directory(path);
        }
    }
    catch(const exception &operation_error)
    {
        show_navigation_error(language.get_text("navigation_failed", {get_user_error_message(operation_error)}));
    }
}

void file_manager_window::listview_entry_row_double_click(listview_item_event_args_t &event)
{
    uint64_t index = event.index;

    if(index < entry_list.size())
    {
        open_entry(entry_list[static_cast<size_t>(index)]);
    }
}

void file_manager_window::icon_view_entry_item_double_click(icon_view_item_event_args_t &event)
{
    uint64_t index = event.index;

    if(index < entry_list.size())
    {
        open_entry(entry_list[static_cast<size_t>(index)]);
    }
}

void file_manager_window::content_viewport_changed(event_args_t &)
{
    request_visible_icon();
}

file_manager_window::file_manager_window(const u32string &name) : file_manager_window_ui(name), executable_directory(drive_management::get_executable_directory())
{
    administrator = easyvrui::get_is_administrator();
    set_startup_position(startup_position_t::center);
    auto placeholder_rectangle = blank_iconview_entry->get_rect();
    auto &window_control_list = get_control_list();

    address_focus_subscription = textbox_path->on_focus_out.add([this](control_base &, event_args_t &)
    {
        if(textbox_path->get_visible() && button_go->get_focused())
        {
            pending_go_address = textbox_path->get_text();
        }
    });

    button_go->on_focus_out += [this](control_base &, event_args_t &)
    {
        pending_go_address.reset();
    };

    address_bar = make_shared<file_address_bar>(U"directory_address_bar", textbox_path);
    address_bar->set_rect(textbox_path->get_rect());

    address_bar->configure_navigation([this](const u32string &value)
    {
        return navigate_to_address(value);
    },

    language.get_text("computer"), [this]()
    {
        vector<filesystem::path> path_list;

        for(const auto &drive : drive_entry_list)
        {
            path_list.push_back(drive.path);
        }

        return path_list;
    });

    window_control_list.add(address_bar);
    size_t icon_index = window_control_list.get_index(*blank_iconview_entry);
    icon_view_entry = make_shared<icon_view>(U"listview_icon_entry");
    listview_entry->set_clear_selection_on_blank_click(true);
    icon_view_entry->set_clear_selection_on_blank_click(true);
    icon_view_entry->set_rect(placeholder_rectangle);
    window_control_list.remove(*blank_iconview_entry);
    blank_iconview_entry->dispose();
    blank_iconview_entry.reset();
    window_control_list.insert(icon_index, icon_view_entry);
    detail_header_height = listview_entry->get_header_height();
    set_title(language.get_text("title", {language.get_text("computer")}));
    button_computer->set_text(language.get_text("computer"));
    button_up->set_text(language.get_text("up"));
    button_go->set_text(language.get_text("go"));
    button_open->set_text(language.get_text("open"));
    button_run_as_administrator->set_text(language.get_text("run_as_administrator"));
    button_refresh->set_text(language.get_text("refresh"));
    combobox_view->get_item_list().assign({language.get_text("view_details"), language.get_text("view_list"), language.get_text("view_small"), language.get_text("view_medium"), language.get_text("view_large"), language.get_text("view_extra_large"), language.get_text("view_tiles"), language.get_text("view_content")});
    listview_navigation->get_column_list()[0u]->set_text(language.get_text("navigation"));

    button_computer->on_click += [this](control_base &, event_args_t &event)
    {
        button_computer_click(event);
    };

    button_up->on_click += [this](control_base &, event_args_t &event)
    {
        button_up_click(event);
    };

    button_go->on_click += [this](control_base &, event_args_t &event)
    {
        button_go_click(event);
    };

    button_open->on_click += [this](control_base &, event_args_t &event)
    {
        button_open_click(event);
    };

    button_run_as_administrator->on_click += [this](control_base &, event_args_t &event)
    {
        button_run_as_administrator_click(event);
    };

    auto update_selection = [this](control_base &, event_args_t &)
    {
        update_action_button_state();
    };

    listview_entry->on_selection_changed += update_selection;
    icon_view_entry->on_selection_changed += update_selection;

    button_refresh->on_click += [this](control_base &, event_args_t &event)
    {
        button_refresh_click(event);
    };

    combobox_view->on_selection_changed += [this](control_base &, event_args_t &event)
    {
        combobox_view_selection_changed(event);
    };

    listview_navigation->on_selection_changed += [this](control_base &, event_args_t &event)
    {
        listview_navigation_selection_changed(event);
    };

    listview_navigation->on_viewport_changed += [this](control_base &, event_args_t &event)
    {
        content_viewport_changed(event);
    };

    listview_entry->on_row_double_click += [this](control_base &, listview_item_event_args_t &event)
    {
        listview_entry_row_double_click(event);
    };

    listview_entry->on_click += [this](control_base &, event_args_t &)
    {
        last_content_click = chrono::steady_clock::now();
    };

    icon_view_entry->on_item_double_click += [this](control_base &, icon_view_item_event_args_t &event)
    {
        icon_view_entry_item_double_click(event);
    };

    listview_entry->on_viewport_changed += [this](control_base &, event_args_t &event)
    {
        content_viewport_changed(event);
    };

    icon_view_entry->on_viewport_changed += [this](control_base &, event_args_t &event)
    {
        content_viewport_changed(event);
    };

    u32string startup_error;

    try
    {
        load_configuration();
    }
    catch(const exception &operation_error)
    {
        startup_error = language.get_text("configuration_warning", {get_user_error_message(operation_error)});
    }

    try
    {
        show_computer();
    }
    catch(const exception &operation_error)
    {
        if(!startup_error.empty())
        {
            startup_error += U"; ";
        }

        startup_error += language.get_text("drive_list_failed", {get_user_error_message(operation_error)});
    }

    if(!startup_error.empty())
    {
        show_navigation_error(startup_error);
    }

    shell_thread = jthread([this](stop_token stop)
    {
        process_shell_request(stop);
    });

    scan_thread = jthread([this](stop_token stop)
    {
        process_scan_request(stop);
    });

    for(auto &thread : volume_thread_list)
    {
        thread = jthread([this](stop_token stop)
        {
            process_volume_request(stop);
        });
    }

    watcher = make_unique<filesystem_watcher>([this, token = update_token](const filesystem_change_t &change)
    {
        if(!token.expired())
        {
            queue_watch_change(change);
        }
    });

    watch_revision = watcher->set_directory(current_directory);

    on_closed += [this](control_base &, event_args_t &)
    {
        update_lifetime.reset();
        watcher->stop();
    };

    const auto INITIAL = get_rect();
    vector<pair<control *, rectangle_t>> initial_control_list;

    for(auto *item : get_control_list().get_item_list())
    {
        if((item->get_type() != U"menubar") && (item != textbox_path.get()))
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
    };
}

file_manager_window::~file_manager_window()
{
    on_size_changed.clear();
    update_lifetime.reset();

    if(watcher)
    {
        watcher->stop();
    }

    for(auto &thread : volume_thread_list)
    {
        thread.request_stop();
    }

    volume_condition.notify_all();

    for(auto &thread : volume_thread_list)
    {
        if(thread.joinable())
        {
            thread.join();
        }
    }

    scan_thread.request_stop();
    scan_condition.notify_all();
    shell_thread.request_stop();
    shell_condition.notify_all();

    if(scan_thread.joinable())
    {
        scan_thread.join();
    }

    if(shell_thread.joinable())
    {
        shell_thread.join();
    }

    button_computer->on_click.clear();
    button_up->on_click.clear();
    button_go->on_click.clear();
    button_go->on_focus_out.clear();
    textbox_path->on_focus_out.remove(address_focus_subscription);
    button_open->on_click.clear();
    button_run_as_administrator->on_click.clear();
    button_refresh->on_click.clear();
    combobox_view->on_selection_changed.clear();
    listview_navigation->on_selection_changed.clear();
    listview_navigation->on_viewport_changed.clear();
    listview_entry->on_row_double_click.clear();
    listview_entry->on_click.clear();
    listview_entry->on_selection_changed.clear();
    listview_entry->on_viewport_changed.clear();
    icon_view_entry->on_item_double_click.clear();
    icon_view_entry->on_selection_changed.clear();
    icon_view_entry->on_viewport_changed.clear();
    on_closed.clear();
}