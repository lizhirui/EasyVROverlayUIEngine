#pragma once

#include "file_manager_window_ui.h"
#include "driver/drive_management.h"
#include "driver/filesystem_watcher.h"
#include "driver/file_manager_language.h"
#include "icon_view.h"
#include "driver/shell_management.h"
#include "driver/volume_query.h"
#include <easyvrui.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace easyvrui
{
    class button;
    class combobox;
    class label;
    class listview;
    class textbox;
    class file_address_bar;
}

class file_manager_window : public file_manager_window_ui
{
    private:
        class listview_access;

        enum class placeholder_icon_type_t
        {
            file,
            folder,
            drive
        };

        struct entry_t
        {
            std::filesystem::path path;
            std::u32string display_name;
            std::u32string type_name;
            std::u32string detail;
            std::u32string modified;
            std::shared_ptr<const drawing_image> icon;
            uint64_t size_byte_count = 0u;
            uint64_t total_byte_count = 0u;
            uint64_t free_byte_count = 0u;
            bool directory = false;
            bool capacity_available = false;
        };

        struct shell_request_t
        {
            uint64_t generation = 0u;
            size_t index = 0u;
            uint32_t size = 0u;
            bool navigation = false;
            std::filesystem::path path;
            bool volume = false;
            bool directory = false;
            uint64_t volume_revision = 0u;
        };

        struct shell_result_t
        {
            shell_request_t request;
            shell_item_info_t info;
            std::optional<drive_entry_t> drive;
        };

        struct scan_request_t
        {
            uint64_t generation = 0u;
            std::filesystem::path path;
            bool address = false;
        };

        struct scan_result_t
        {
            scan_request_t request;
            std::vector<entry_t> entry_list;
            std::u32string error;
            bool opened = false;
            bool file = false;
        };

        static constexpr std::chrono::milliseconds DOUBLE_CLICK_INTERVAL{500};
        std::shared_ptr<icon_view> icon_view_entry;
        std::shared_ptr<easyvrui::file_address_bar> address_bar;
        std::optional<std::u32string> pending_go_address;
        uint64_t address_focus_subscription = 0u;
        std::filesystem::path executable_directory;
        bool administrator = false;
        file_manager_language language;
        shell_management shell;
        std::optional<std::filesystem::path> current_directory;
        std::unordered_map<std::wstring, std::filesystem::path> association_map;
        std::unordered_map<std::wstring, file_view_mode_t> folder_view_mode_map;
        std::vector<drive_entry_t> drive_entry_list;
        std::vector<entry_t> entry_list;
        std::vector<entry_t> navigation_list;
        std::unordered_set<std::wstring> requested_icon_set;
        std::unordered_set<size_t> loaded_icon_index_set;
        std::unordered_map<uint64_t, std::shared_ptr<const drawing_image>> placeholder_icon_map;
        uint64_t detail_header_height = 0u;
        file_view_mode_t view_mode = file_view_mode_t::details;
        file_view_mode_t default_view_mode = file_view_mode_t::details;
        file_view_mode_t computer_view_mode = file_view_mode_t::tiles;
        uint64_t generation = 0u;
        bool updating_view = false;
        bool updating_navigation = false;
        bool content_refresh_pending = false;
        std::chrono::steady_clock::time_point last_content_click{};
        std::mutex shell_lock;
        std::condition_variable_any shell_condition;
        std::deque<shell_request_t> shell_request_list;
        std::vector<shell_result_t> shell_result_list;
        std::condition_variable_any volume_condition;
        std::deque<shell_request_t> volume_request_list;
        std::unordered_set<std::filesystem::path> volume_query_set;
        uint64_t volume_revision = 0u;
        std::shared_ptr<uint8_t> update_lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        std::weak_ptr<uint8_t> update_token = update_lifetime;
        std::unique_ptr<filesystem_watcher> watcher;
        uint64_t watch_revision = 0u;
        std::mutex watch_lock;
        std::optional<filesystem_change_t> pending_directory_change;
        bool pending_computer_change = false;
        bool watch_callback_queued = false;
        bool scan_inflight = false;
        bool scan_refresh_pending = false;
        std::atomic<bool> result_callback_queued{false};
        std::atomic<uint64_t> active_scan_generation{0u};
        std::mutex scan_lock;
        std::condition_variable_any scan_condition;
        std::optional<scan_request_t> pending_scan;
        std::optional<scan_result_t> completed_scan;
        std::jthread shell_thread;
        std::array<std::jthread, volume_query::WORKER_COUNT> volume_thread_list;
        std::jthread scan_thread;

        std::wstring get_lowercase_text(const std::wstring &value) const;
        std::u32string get_display_text(std::wstring text) const;
        std::u32string get_path_text(const std::filesystem::path &path) const;
        std::u32string get_drive_text(const drive_entry_t &drive) const;
        std::u32string get_drive_type_text(const drive_entry_t &drive) const;
        std::u32string get_size_text(uint64_t byte_count) const;
        std::u32string get_modified_text(const std::filesystem::path &path) const;
        uint32_t get_icon_size() const;
        std::shared_ptr<const drawing_image> get_placeholder_icon(placeholder_icon_type_t type, uint32_t size);
        std::shared_ptr<const drawing_image> get_display_icon(const entry_t &entry, uint32_t size, bool drive);
        std::pair<size_t, size_t> get_visible_entry_range() const;
        std::wstring get_icon_request_key(const std::filesystem::path &path, uint32_t size, bool navigation) const;
        std::string get_view_mode_key(file_view_mode_t mode) const;
        std::optional<file_view_mode_t> get_view_mode_from_key(const std::string &key) const;
        void select_view_mode(file_view_mode_t mode);
        void show_navigation_error(const std::u32string &text);
        void load_configuration();
        void save_view_mode(bool update_view);
        void populate_navigation();
        void populate_content();
        void apply_view_mode();
        void show_computer();
        bool show_directory(const std::filesystem::path &path);
        bool navigate_to_address(const std::u32string &value);
        void refresh_location();
        const entry_t *get_selected_entry() const;
        bool is_administrator_launchable(const entry_t &entry) const;
        void update_action_button_state();
        bool open_path(const std::filesystem::path &path, bool run_as_administrator = false);
        bool open_entry(const entry_t &entry, bool run_as_administrator = false);
        void open_selected_entry(bool run_as_administrator = false);
        void request_visible_icon();
        void queue_shell_request(size_t index, bool navigation);
        void process_shell_request(std::stop_token stop);
        void process_volume_request(std::stop_token stop);
        void dispatch_pending_result();
        void queue_watch_change(const filesystem_change_t &change);
        void apply_watch_change();
        void request_directory_refresh();
        void refresh_computer_metadata();
        void process_scan_request(std::stop_token stop);
        void apply_shell_result();
        void apply_scan_result();
        void refresh_pending_drive_volume();
        void invalidate_drive_volume();
        void button_computer_click(easyvrui::event_args_t &event);
        void button_up_click(easyvrui::event_args_t &event);
        void button_go_click(easyvrui::event_args_t &event);
        void button_open_click(easyvrui::event_args_t &event);
        void button_run_as_administrator_click(easyvrui::event_args_t &event);
        void button_refresh_click(easyvrui::event_args_t &event);
        void combobox_view_selection_changed(easyvrui::event_args_t &event);
        void listview_navigation_selection_changed(easyvrui::event_args_t &event);
        void listview_entry_row_double_click(easyvrui::listview_item_event_args_t &event);
        void icon_view_entry_item_double_click(icon_view_item_event_args_t &event);
        void content_viewport_changed(easyvrui::event_args_t &event);

    public:
        explicit file_manager_window(const std::u32string &name);
        ~file_manager_window() override;
        virtual void poll_shell_result();
};