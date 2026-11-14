#include "file_manager_window.h"
#include "easyvr/internal/control_access.h"
#include "easyvr/common/error.h"
#include "drawing_image.h"
#include "easyvr/application_catalog.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/label.h"
#include "easyvr/control/listview.h"
#include "easyvr/control/property.h"
#include "easyvr/control/textbox.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/geometry/pose.h"
#include "easyvr/geometry/quat.h"
#include "easyvr/geometry/vec3.h"
#include <algorithm>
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
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvr;

wstring file_manager_window::get_lowercase_text(const wstring &value) const
{
    wstring result = value;

    transform(result.begin(), result.end(), result.begin(), [](wchar_t character)
    {
        return static_cast<wchar_t>(towlower(character));
    });

    return result;
}

u32string file_manager_window::get_path_text(const filesystem::path &path) const
{
    return convert_wstr_to_u32str(path.wstring());
}

u32string file_manager_window::get_drive_text(const drive_entry_t &drive) const
{
    if(drive.label.empty())
    {
        return get_path_text(drive.path);
    }

    return ((convert_wstr_to_u32str(drive.label) + U" (") + get_path_text(drive.path)) + U")";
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
    return convert_wstr_to_u32str(drive_catalog::get_byte_count_text(byte_count));
}

u32string file_manager_window::get_modified_text(const filesystem::path &path) const
{
    error_code error;
    auto file_time = filesystem::last_write_time(path, error);

    if(error)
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
    return convert_wstr_to_u32str(output.str());
}

uint32_t file_manager_window::get_icon_size() const
{
    if(view_mode == file_view_mode_t::small)
    {
        return 16u;
    }

    if((view_mode == file_view_mode_t::details) || (view_mode == file_view_mode_t::list))
    {
        return 24u;
    }

    if(view_mode == file_view_mode_t::medium)
    {
        return 48u;
    }

    if(view_mode == file_view_mode_t::large)
    {
        return 96u;
    }

    if(view_mode == file_view_mode_t::extra_large)
    {
        return 192u;
    }

    return 48u;
}

shared_ptr<const drawing_image> file_manager_window::get_placeholder_icon(placeholder_icon_type_t type, uint32_t size)
{
    uint64_t key = (static_cast<uint64_t>(type) << 32u) | static_cast<uint64_t>(size);
    auto cached = placeholder_icon_map.find(key);

    if(cached != placeholder_icon_map.end())
    {
        return cached->second;
    }

    size_t pixel_count = static_cast<size_t>(size) * static_cast<size_t>(size);
    vector<uint8_t> pixel_data(pixel_count * size_t{4u}, 0u);

    auto paint = [&pixel_data, size](uint32_t left, uint32_t top, uint32_t right, uint32_t bottom, uint32_t color)
    {
        for(uint32_t y = top;y < bottom;y++)
        {
            for(uint32_t x = left;x < right;x++)
            {
                size_t offset = ((static_cast<size_t>(y) * static_cast<size_t>(size)) + static_cast<size_t>(x)) * size_t{4u};
                pixel_data[offset] = static_cast<uint8_t>(color >> 24u);
                pixel_data[offset + size_t{1u}] = static_cast<uint8_t>(color >> 16u);
                pixel_data[offset + size_t{2u}] = static_cast<uint8_t>(color >> 8u);
                pixel_data[offset + size_t{3u}] = static_cast<uint8_t>(color);
            }
        }
    };

    if(type == placeholder_icon_type_t::folder)
    {
        paint(size / 8u, size / 4u, size / 2u, size / 2u, COLOR_PLACEHOLDER_FOLDER);
        paint(size / 8u, size / 3u, (size * 7u) / 8u, (size * 3u) / 4u, COLOR_PLACEHOLDER_FOLDER);
        paint(size / 8u, (size * 2u) / 3u, (size * 7u) / 8u, (size * 3u) / 4u, COLOR_PLACEHOLDER_DETAIL);
    }
    else if(type == placeholder_icon_type_t::drive)
    {
        paint(size / 8u, size / 3u, (size * 7u) / 8u, (size * 2u) / 3u, COLOR_PLACEHOLDER_DRIVE);
        paint(size / 8u, (size * 2u) / 3u, (size * 7u) / 8u, (size * 3u) / 4u, COLOR_PLACEHOLDER_DETAIL);
    }
    else
    {
        paint(size / 4u, size / 8u, (size * 3u) / 4u, (size * 7u) / 8u, COLOR_PLACEHOLDER_FILE);
        paint(size / 3u, size / 2u, (size * 2u) / 3u, (size * 2u) / 3u, COLOR_PLACEHOLDER_DETAIL);
    }

    auto file_icon = make_shared<drawing_image>(size, size, move(pixel_data));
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

    if(current_directory && ((view_mode == file_view_mode_t::details) || (view_mode == file_view_mode_t::list)))
    {
        first = static_cast<size_t>(control_access::get_scroll_offset(*(listview_entry)));
        count = static_cast<size_t>(CONTENT_RECTANGLE.height / ROW_HEIGHT) + size_t{2u};
    }
    else
    {
        first = static_cast<size_t>(iconview_entry->get_first_visible_index());
        count = static_cast<size_t>(iconview_entry->get_visible_count()) + size_t{8u};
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

void file_manager_window::set_error_text(const u32string &text)
{
    error_label->set_text(text);
    error_label->set_visible(!text.empty());
}

void file_manager_window::load_configuration()
{
    filesystem::path configuration_path = executable_directory / L"file_manager.json";
    json configuration = json::object();

    if(filesystem::exists(configuration_path))
    {
        ifstream input(configuration_path, ios::binary);
        easyvr::REQUIRE(static_cast<bool>(input), easyvr::error_key_t::operation_failed, easyvr::convert_u32str_to_str(configuration_path.u32string()));
        input >> configuration;
    }

    easyvr::REQUIRE(configuration.is_object(), easyvr::error_key_t::property_type_mismatch, easyvr::convert_u32str_to_str(configuration_path.u32string()) + string(":root"));

    if(configuration.contains("view_mode"))
    {
        easyvr::REQUIRE(configuration.at("view_mode").is_string(), easyvr::error_key_t::property_type_mismatch, string("view_mode"));
        auto mode = get_view_mode_from_key(configuration.at("view_mode").get<string>());
        easyvr::REQUIRE(mode.has_value(), easyvr::error_key_t::property_type_mismatch, string("view_mode"));
        default_view_mode = *mode;
    }

    unordered_map<wstring, file_view_mode_t> next_folder_view_mode_map;

    if(configuration.contains("folder_view_mode_map"))
    {
        const json &folder_map = configuration.at("folder_view_mode_map");
        easyvr::REQUIRE(folder_map.is_object(), easyvr::error_key_t::property_type_mismatch, string("folder_view_mode_map"));

        for(auto iterator = folder_map.begin();iterator != folder_map.end();iterator++)
        {
            easyvr::REQUIRE(iterator.value().is_string(), easyvr::error_key_t::property_type_mismatch, string("folder_view_mode_map.") + iterator.key());
            auto mode = get_view_mode_from_key(iterator.value().get<string>());
            easyvr::REQUIRE(mode.has_value(), easyvr::error_key_t::property_type_mismatch, string("folder_view_mode_map.") + iterator.key());
            wstring path = convert_u32str_to_wstr(convert_str_to_u32str(iterator.key()));
            next_folder_view_mode_map.insert_or_assign(path, *mode);
        }
    }

    unordered_map<wstring, filesystem::path> next_association_map;

    if(configuration.contains("association_map"))
    {
        const json &entry_map = configuration.at("association_map");
        easyvr::REQUIRE(entry_map.is_object(), easyvr::error_key_t::property_type_mismatch, string("association_map"));

        for(auto iterator = entry_map.begin();iterator != entry_map.end();iterator++)
        {
            easyvr::REQUIRE(iterator.value().is_string(), easyvr::error_key_t::property_type_mismatch, string("association_map.") + iterator.key());
            wstring extension = get_lowercase_text(convert_u32str_to_wstr(convert_str_to_u32str(iterator.key())));
            easyvr::REQUIRE((extension.size() >= 2u) && (extension.front() == L'.'), easyvr::error_key_t::property_type_mismatch, string("association_map.") + iterator.key());
            filesystem::path manifest_path(convert_u32str_to_wstr(convert_str_to_u32str(iterator.value().get<string>())));

            if(manifest_path.is_relative())
            {
                manifest_path = executable_directory / manifest_path;
            }

            easyvr::REQUIRE(get_lowercase_text(manifest_path.extension().wstring()) == L".easyvr", easyvr::error_key_t::property_type_mismatch, string("association_map.") + iterator.key());
            next_association_map[extension] = manifest_path.lexically_normal();
        }
    }

    filesystem::path designer_manifest = executable_directory / L"form_designer.easyvr";

    if(!next_association_map.contains(L".easyvrui") && filesystem::is_regular_file(designer_manifest))
    {
        next_association_map.emplace(L".easyvrui", designer_manifest);
    }

    association_map = move(next_association_map);
    folder_view_mode_map = move(next_folder_view_mode_map);
    select_view_mode(current_directory ? (folder_view_mode_map.contains(current_directory->wstring()) ? folder_view_mode_map.at(current_directory->wstring()) : default_view_mode) : default_view_mode);

    if(!filesystem::exists(configuration_path))
    {
        save_view_mode();
    }
}

void file_manager_window::save_view_mode()
{
    filesystem::path configuration_path = executable_directory / L"file_manager.json";
    json configuration = json::object();

    if(filesystem::exists(configuration_path))
    {
        ifstream input(configuration_path, ios::binary);
        easyvr::REQUIRE(static_cast<bool>(input), easyvr::error_key_t::operation_failed, easyvr::convert_u32str_to_str(configuration_path.u32string()));
        input >> configuration;
    }

    easyvr::REQUIRE(configuration.is_object(), easyvr::error_key_t::property_type_mismatch, easyvr::convert_u32str_to_str(configuration_path.u32string()) + string(":root"));

    if(!configuration.contains("association_map"))
    {
        configuration["association_map"] = json::object();
    }

    filesystem::path designer_manifest = executable_directory / L"form_designer.easyvr";

    if(!configuration.at("association_map").contains(".easyvrui") && filesystem::is_regular_file(designer_manifest))
    {
        configuration["association_map"][".easyvrui"] = "form_designer.easyvr";
    }

    configuration["view_mode"] = get_view_mode_key(default_view_mode);
    json folder_map = json::object();

    for(const auto &[path, mode] : folder_view_mode_map)
    {
        folder_map[convert_u32str_to_str(convert_wstr_to_u32str(path))] = get_view_mode_key(mode);
    }

    configuration["folder_view_mode_map"] = move(folder_map);
    ofstream output(configuration_path, ios::binary | ios::trunc);
    easyvr::REQUIRE(static_cast<bool>(output), easyvr::error_key_t::operation_failed, easyvr::convert_u32str_to_str(configuration_path.u32string()));
    (output << configuration.dump(4)) << '\n';
    easyvr::REQUIRE(static_cast<bool>(output), easyvr::error_key_t::operation_failed, easyvr::convert_u32str_to_str(configuration_path.u32string()));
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

    vector<listview_row_t> row_list;
    row_list.reserve(navigation_list.size());

    for(size_t index = 0u;index < navigation_list.size();index++)
    {
        const entry_t &entry = navigation_list[index];
        bool drive = entry.path.empty() || (entry.path == entry.path.root_path());
        row_list.push_back(listview_row_t{static_cast<uint64_t>(index) + 1u, {entry.display_name}, get_display_icon(entry, 24u, drive)});
    }

    updating_navigation = true;
    listview_navigation->set_selected_index(-1);
    listview_navigation->set_row_list(move(row_list));
    updating_navigation = false;
}

void file_manager_window::populate_content()
{
    vector<listview_row_t> row_list;
    vector<icon_view_item_t> item_list;
    row_list.reserve(entry_list.size());
    item_list.reserve(entry_list.size());
    auto [first, end] = get_visible_entry_range();
    uint32_t icon_size = current_directory ? get_icon_size() : 48u;

    for(size_t index = 0u;index < entry_list.size();index++)
    {
        const entry_t &entry = entry_list[index];
        u32string size = entry.directory ? u32string{} : get_size_text(entry.size_byte_count);
        shared_ptr<const drawing_image> file_icon = ((index >= first) && (index < end)) ? get_display_icon(entry, icon_size, !current_directory) : entry.icon;
        row_list.push_back(listview_row_t{static_cast<uint64_t>(index) + 1u, {entry.display_name, entry.type_name, size, entry.modified}, file_icon});
        item_list.push_back(icon_view_item_t{static_cast<uint64_t>(index) + 1u, entry.display_name, entry.type_name, entry.detail, file_icon, entry.total_byte_count, entry.free_byte_count, entry.capacity_available});
    }

    listview_entry->set_row_list(move(row_list));
    iconview_entry->set_item_list(move(item_list));
}

void file_manager_window::apply_view_mode()
{
    bool tabular = current_directory && ((view_mode == file_view_mode_t::details) || (view_mode == file_view_mode_t::list));
    listview_entry->set_visible(tabular);
    iconview_entry->set_visible(!tabular);
    iconview_entry->set_mode(current_directory ? view_mode : file_view_mode_t::tiles);

    if(view_mode == file_view_mode_t::list)
    {
        listview_entry->set_column_list({listview_column_t{language.get_text("column_name"), 880u}});
        listview_entry->set_header_height(0u);
    }
    else
    {
        listview_entry->set_column_list({listview_column_t{language.get_text("column_name"), 420u}, listview_column_t{language.get_text("column_type"), 174u}, listview_column_t{language.get_text("column_size"), 116u}, listview_column_t{language.get_text("column_modified"), 190u}});
        listview_entry->set_header_height(HEADER_HEIGHT);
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
    content_refresh_pending = false;
    last_content_refresh = chrono::steady_clock::now();
    request_visible_icon();
}

void file_manager_window::show_computer()
{
    drive_entry_list = drive_catalog::get_drive_list();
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

        if(drive.capacity_available)
        {
            entry.detail = language.get_text("drive_capacity", {convert_wstr_to_u32str(drive_catalog::get_byte_count_text(drive.free_byte_count)), convert_wstr_to_u32str(drive_catalog::get_byte_count_text(drive.total_byte_count))});
        }

        entry_list.push_back(move(entry));
    }

    current_directory.reset();
    select_view_mode(default_view_mode);
    generation++;
    active_scan_generation.store(generation);
    loaded_icon_index_set.clear();
    requested_icon_set.clear();
    {
        lock_guard guard(shell_lock);
        shell_request_list.clear();
        shell_result_list.clear();
    }
    {
        lock_guard guard(scan_lock);
        pending_scan.reset();
        completed_scan.reset();
    }

    listview_entry->set_selected_index(-1);
    control_access::set_scroll_offset(*(listview_entry), 0u);
    iconview_entry->set_selected_index(-1);
    textbox_path->set_text(language.get_text("computer"));
    set_title(language.get_text("title", {language.get_text("computer")}));
    set_error_text(U"");
    populate_navigation();
    apply_view_mode();
}

void file_manager_window::show_directory(const filesystem::path &path)
{
    error_code error;
    filesystem::path normalized_path = filesystem::weakly_canonical(path, error);

    if(error)
    {
        normalized_path = path.lexically_normal();
        error.clear();
    }

    if(!filesystem::is_directory(normalized_path, error))
    {
        set_error_text(error ? language.get_text("directory_error", {convert_str_to_u32str(error.message())}) : language.get_text("directory_unavailable"));
        return;
    }

    current_directory = normalized_path;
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
        shell_result_list.clear();
    }

    listview_entry->set_selected_index(-1);
    control_access::set_scroll_offset(*(listview_entry), 0u);
    iconview_entry->set_selected_index(-1);
    textbox_path->set_text(get_path_text(normalized_path));
    set_title(language.get_text("title", {get_path_text(normalized_path)}));
    set_error_text(U"");
    populate_navigation();
    apply_view_mode();
    {
        lock_guard guard(scan_lock);
        pending_scan = scan_request_t{generation, normalized_path};
        completed_scan.reset();
    }

    scan_condition.notify_one();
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

void file_manager_window::open_path(const filesystem::path &path)
{
    try
    {
        error_code error;

        if(filesystem::is_directory(path, error))
        {
            show_directory(path);
            return;
        }

        if(error || !filesystem::is_regular_file(path, error))
        {
            set_error_text(error ? language.get_text("item_open_error", {convert_str_to_u32str(error.message())}) : language.get_text("item_cannot_open"));
            return;
        }

        if(get_lowercase_text(path.extension().wstring()) == L".easyvr")
        {
            launch_application(path);
            set_error_text(U"");
            return;
        }

        auto association = association_map.find(get_lowercase_text(path.extension().wstring()));

        if(association == association_map.end())
        {
            set_error_text(language.get_text("no_association", {get_path_text(path.extension())}));
            return;
        }

        launch_application(association->second, {get_path_text(filesystem::absolute(path))});
        set_error_text(U"");
    }
    catch(const exception &error)
    {
        set_error_text(language.get_text("open_failed", {convert_str_to_u32str(get_error_message(error))}));
    }
}

void file_manager_window::open_selected_entry()
{
    int64_t selected_index = (current_directory && ((view_mode == file_view_mode_t::details) || (view_mode == file_view_mode_t::list))) ? listview_entry->get_selected_index() : iconview_entry->get_selected_index();

    if((selected_index < 0) || (static_cast<size_t>(selected_index) >= entry_list.size()))
    {
        set_error_text(U"");
        return;
    }

    open_path(entry_list[static_cast<size_t>(selected_index)].path);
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

    uint32_t size = navigation ? 24u : (current_directory ? get_icon_size() : 48u);
    wstring key = get_icon_request_key(path, size, navigation);

    if(!requested_icon_set.insert(key).second)
    {
        return;
    }

    shell_request_t request{generation, index, size, navigation, path};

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
            shell_request_list.push_back(move(request));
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
            requested_icon_set.erase(get_icon_request_key(entry_list[index].path, current_directory ? get_icon_size() : 48u, false));
            released = true;
        }

        iterator = loaded_icon_index_set.erase(iterator);
    }

    if(released)
    {
        populate_content();
        content_refresh_pending = false;
        last_content_refresh = chrono::steady_clock::now();
    }

    size_t first_navigation = max(size_t{1u}, static_cast<size_t>(control_access::get_scroll_offset(*(listview_navigation))));
    size_t navigation_count = static_cast<size_t>(NAV_RECTANGLE.height / NAV_ROW_HEIGHT) + size_t{2u};
    size_t end_navigation = min(navigation_list.size(), first_navigation + navigation_count);
    uint32_t content_icon_size = current_directory ? get_icon_size() : 48u;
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
                drive_catalog::refresh_drive_volume(drive, stop);
                result.drive = move(drive);
            }
            else
            {
                result.info = shell.get_item_info(request.path, request.size);
            }

            lock_guard guard(shell_lock);
            shell_result_list.push_back(move(result));
        }
        catch(const exception &)
        {
        }
    }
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
            error_code error;
            shell_visibility_t visibility = shell.get_visibility_setting();
            filesystem::directory_iterator iterator(request.path, filesystem::directory_options::skip_permission_denied, error);

            if(!error)
            {
                result.opened = true;

                for(;iterator != filesystem::directory_iterator{};iterator.increment(error))
                {
                    if((stop.stop_requested() || (active_scan_generation.load() != request.generation)) || error)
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

            if(error)
            {
                result.error = error.message();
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
        catch(const exception &error)
        {
            result.error = get_error_message(error);
        }

        if(stop.stop_requested() || (active_scan_generation.load() != request.generation))
        {
            continue;
        }

        lock_guard guard(scan_lock);
        completed_scan = move(result);
    }
}

void file_manager_window::apply_scan_result()
{
    optional<scan_result_t> result;
    {
        lock_guard guard(scan_lock);
        result.swap(completed_scan);
    }

    if(((!result || !current_directory) || (result->request.generation != generation)) || (result->request.path != (*current_directory)))
    {
        return;
    }

    entry_list = move(result->entry_list);
    populate_content();

    if(result->error.empty())
    {
        set_error_text(U"");
    }
    else
    {
        set_error_text(language.get_text(result->opened ? "directory_partial" : "directory_open_error", {convert_str_to_u32str(result->error)}));
    }

    request_visible_icon();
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
            if(((request.generation != generation) || !result.drive) || (request.index >= drive_entry_list.size()))
            {
                continue;
            }

            auto &drive = drive_entry_list[request.index];

            if(drive.path != request.path)
            {
                continue;
            }

            drive.label = move(result.drive->label);
            drive.total_byte_count = result.drive->total_byte_count;
            drive.free_byte_count = result.drive->free_byte_count;
            drive.capacity_available = result.drive->capacity_available;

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

        if(!request.navigation && (request.size != (current_directory ? get_icon_size() : 48u)))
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

        if(!result.info.display_name.empty())
        {
            entry.display_name = convert_wstr_to_u32str(result.info.display_name);
        }

        if(!result.info.type_name.empty())
        {
            entry.type_name = convert_wstr_to_u32str(result.info.type_name);
        }

        entry.icon = move(result.info.icon);

        if(!request.navigation && entry.icon)
        {
            loaded_icon_index_set.insert(request.index);
        }

        navigation_changed |= request.navigation;
        content_changed |= !request.navigation;
    }

    if(navigation_changed)
    {
        vector<listview_row_t> row_list;
        row_list.reserve(navigation_list.size());

        for(size_t index = 0u;index < navigation_list.size();index++)
        {
            const entry_t &entry = navigation_list[index];
            bool drive = entry.path.empty() || (entry.path == entry.path.root_path());
            row_list.push_back(listview_row_t{static_cast<uint64_t>(index) + 1u, {entry.display_name}, get_display_icon(entry, 24u, drive)});
        }

        updating_navigation = true;
        listview_navigation->set_row_list(move(row_list));
        updating_navigation = false;
    }

    content_refresh_pending |= content_changed;

    if((content_refresh_pending && ((chrono::steady_clock::now() - last_content_refresh) >= CONTENT_REFRESH_INTERVAL)) && ((chrono::steady_clock::now() - last_content_click) >= DOUBLE_CLICK_INTERVAL))
    {
        populate_content();
        content_refresh_pending = false;
        last_content_refresh = chrono::steady_clock::now();
    }
}

void file_manager_window::refresh_pending_drive_volume()
{
    size_t pending_index = drive_entry_list.size();

    for(size_t index = 0u;index < drive_entry_list.size();index++)
    {
        if(drive_entry_list[index].volume_pending)
        {
            pending_index = index;
            break;
        }
    }

    if(pending_index >= drive_entry_list.size())
    {
        return;
    }

    drive_entry_t &drive = drive_entry_list[pending_index];
    drive.volume_pending = false;
    {
        lock_guard guard(shell_lock);
        shell_request_list.push_back(shell_request_t{generation, pending_index, 0u, false, drive.path, true});
    }

    shell_condition.notify_one();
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

void file_manager_window::button_computer_click(event_data_t &)
{
    try
    {
        show_computer();
    }
    catch(const exception &error)
    {
        set_error_text(language.get_text("drive_list_failed", {convert_str_to_u32str(get_error_message(error))}));
    }
}

void file_manager_window::button_up_click(event_data_t &event)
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
    catch(const exception &error)
    {
        set_error_text(language.get_text("navigation_failed", {convert_str_to_u32str(get_error_message(error))}));
    }
}

void file_manager_window::button_go_click(event_data_t &event)
{
    try
    {
        u32string location = textbox_path->get_text();

        if(location.empty() || (location == language.get_text("computer")))
        {
            button_computer_click(event);
            return;
        }

        filesystem::path path(convert_u32str_to_wstr(location));

        if(path.is_relative() && current_directory)
        {
            path = (*current_directory) / path;
        }

        open_path(path);
    }
    catch(const exception &error)
    {
        set_error_text(language.get_text("navigation_failed", {convert_str_to_u32str(get_error_message(error))}));
    }
}

void file_manager_window::button_open_click(event_data_t &)
{
    open_selected_entry();
}

void file_manager_window::button_refresh_click(event_data_t &)
{
    try
    {
        load_configuration();
        refresh_location();
    }
    catch(const exception &error)
    {
        set_error_text(language.get_text("refresh_failed", {convert_str_to_u32str(get_error_message(error))}));
    }
}

void file_manager_window::combobox_view_selection_changed(event_data_t &)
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
        default_view_mode = view_mode;
    }

    apply_view_mode();

    try
    {
        save_view_mode();
    }
    catch(const exception &error)
    {
        set_error_text(language.get_text("configuration_warning", {convert_str_to_u32str(get_error_message(error))}));
    }
}

void file_manager_window::listview_navigation_selection_changed(event_data_t &)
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
    catch(const exception &error)
    {
        set_error_text(language.get_text("navigation_failed", {convert_str_to_u32str(get_error_message(error))}));
    }
}

void file_manager_window::listview_entry_row_double_click(event_data_t &event)
{
    uint64_t index = event.data.get_property<uint64_t>(U"row_index");

    if(index < entry_list.size())
    {
        open_path(entry_list[static_cast<size_t>(index)].path);
    }
}

void file_manager_window::iconview_entry_item_double_click(event_data_t &event)
{
    uint64_t index = event.data.get_property<uint64_t>(U"index");

    if(index < entry_list.size())
    {
        open_path(entry_list[static_cast<size_t>(index)].path);
    }
}

void file_manager_window::content_scroll_offset_changed(event_data_t &)
{
    request_visible_icon();
}

void file_manager_window::textbox_path_key_down(event_data_t &event)
{
    if(!event.data.contains(U"key"))
    {
        return;
    }

    const u32string &key = event.data.get_property<u32string>(U"key");

    if((key == U"Enter") || (key == U"Return"))
    {
        button_go_click(event);
    }
}

void file_manager_window::file_manager_window_shown(control_base &, event_data_t &)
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

file_manager_window::file_manager_window(const u32string &name) : window(name), executable_directory(drive_catalog::get_executable_directory()), language(executable_directory)
{
    on_shown += [this](control_base &source, event_data_t &event)
    {
        file_manager_window_shown(source, event);
    };

    set_title(language.get_text("title", {language.get_text("computer")}));
    set_rect(WINDOW_RECTANGLE);
    button_computer = make_shared<button>(U"button_computer");
    button_computer->set_rect(COMPUTER_RECTANGLE);
    button_computer->set_text(language.get_text("computer"));
    get_control_list().add(button_computer);
    button_up = make_shared<button>(U"button_up");
    button_up->set_rect(UP_RECTANGLE);
    button_up->set_text(language.get_text("up"));
    get_control_list().add(button_up);
    textbox_path = make_shared<textbox>(U"textbox_path");
    textbox_path->set_rect(PATH_RECTANGLE);
    get_control_list().add(textbox_path);
    button_go = make_shared<button>(U"button_go");
    button_go->set_rect(GO_RECTANGLE);
    button_go->set_text(language.get_text("go"));
    get_control_list().add(button_go);
    combobox_view = make_shared<combobox>(U"combobox_view");
    combobox_view->set_rect(VIEW_RECTANGLE);
    combobox_view->item_list.assign({language.get_text("view_details"), language.get_text("view_list"), language.get_text("view_small"), language.get_text("view_medium"), language.get_text("view_large"), language.get_text("view_extra_large"), language.get_text("view_tiles"), language.get_text("view_content")});
    get_control_list().add(combobox_view);
    listview_navigation = make_shared<listview>(U"listview_navigation");
    listview_navigation->set_rect(NAV_RECTANGLE);
    listview_navigation->set_column_list({listview_column_t{language.get_text("navigation"), 220u}});
    listview_navigation->set_header_height(HEADER_HEIGHT);
    listview_navigation->set_row_height(NAV_ROW_HEIGHT);
    get_control_list().add(listview_navigation);
    listview_entry = make_shared<listview>(U"listview_entry");
    listview_entry->set_rect(CONTENT_RECTANGLE);
    listview_entry->set_row_height(ROW_HEIGHT);
    get_control_list().add(listview_entry);
    iconview_entry = make_shared<icon_view>(U"iconview_entry");
    iconview_entry->set_rect(CONTENT_RECTANGLE);
    get_control_list().add(iconview_entry);
    error_label = make_shared<label>(U"error");
    error_label->set_rect(STATUS_RECTANGLE);
    error_label->set_visible(false);
    get_control_list().add(error_label);
    button_open = make_shared<button>(U"button_open");
    button_open->set_rect(OPEN_RECTANGLE);
    button_open->set_text(language.get_text("open"));
    get_control_list().add(button_open);
    button_refresh = make_shared<button>(U"button_refresh");
    button_refresh->set_rect(REFRESH_RECTANGLE);
    button_refresh->set_text(language.get_text("refresh"));
    get_control_list().add(button_refresh);

    button_computer->on_click += [this](control_base &, event_data_t &event)
    {
        button_computer_click(event);
    };

    button_up->on_click += [this](control_base &, event_data_t &event)
    {
        button_up_click(event);
    };

    button_go->on_click += [this](control_base &, event_data_t &event)
    {
        button_go_click(event);
    };

    button_open->on_click += [this](control_base &, event_data_t &event)
    {
        button_open_click(event);
    };

    button_refresh->on_click += [this](control_base &, event_data_t &event)
    {
        button_refresh_click(event);
    };

    combobox_view->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        combobox_view_selection_changed(event);
    };

    listview_navigation->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        listview_navigation_selection_changed(event);
    };

    listview_navigation->on_scroll_offset_changed += [this](control_base &, event_data_t &event)
    {
        content_scroll_offset_changed(event);
    };

    listview_entry->on_row_double_click += [this](control_base &, event_data_t &event)
    {
        listview_entry_row_double_click(event);
    };

    listview_entry->on_click += [this](control_base &, event_data_t &)
    {
        last_content_click = chrono::steady_clock::now();
    };

    iconview_entry->on_item_double_click += [this](control_base &, event_data_t &event)
    {
        iconview_entry_item_double_click(event);
    };

    listview_entry->on_scroll_offset_changed += [this](control_base &, event_data_t &event)
    {
        content_scroll_offset_changed(event);
    };

    iconview_entry->on_scroll_offset_changed += [this](control_base &, event_data_t &event)
    {
        content_scroll_offset_changed(event);
    };

    textbox_path->on_key_down += [this](control_base &, event_data_t &event)
    {
        textbox_path_key_down(event);
    };

    u32string startup_error;

    try
    {
        load_configuration();
    }
    catch(const exception &error)
    {
        startup_error = language.get_text("configuration_warning", {convert_str_to_u32str(get_error_message(error))});
    }

    try
    {
        show_computer();
    }
    catch(const exception &error)
    {
        if(!startup_error.empty())
        {
            startup_error += U"; ";
        }

        startup_error += language.get_text("drive_list_failed", {convert_str_to_u32str(get_error_message(error))});
    }

    if(!startup_error.empty())
    {
        set_error_text(startup_error);
    }

    shell_thread = jthread([this](stop_token stop)
    {
        process_shell_request(stop);
    });

    scan_thread = jthread([this](stop_token stop)
    {
        process_scan_request(stop);
    });
}

file_manager_window::~file_manager_window()
{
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
    button_open->on_click.clear();
    button_refresh->on_click.clear();
    combobox_view->on_selection_changed.clear();
    listview_navigation->on_selection_changed.clear();
    listview_navigation->on_scroll_offset_changed.clear();
    listview_entry->on_row_double_click.clear();
    listview_entry->on_click.clear();
    listview_entry->on_scroll_offset_changed.clear();
    iconview_entry->on_item_double_click.clear();
    iconview_entry->on_scroll_offset_changed.clear();
    textbox_path->on_key_down.clear();
    on_shown.clear();
}

void file_manager_window::update_initial_placement()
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