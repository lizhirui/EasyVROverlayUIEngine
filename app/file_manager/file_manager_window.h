#pragma once

#include "driver/drive_catalog.h"
#include "driver/file_manager_language.h"
#include "icon_view.h"
#include "driver/shell_catalog.h"
#include "easyvr/control/window.h"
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

namespace easyvr
{
    class button;
    class combobox;
    class label;
    class listview;
    class textbox;
}

class file_manager_window : public easyvr::window
{
    private:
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
        };

        struct scan_result_t
        {
            scan_request_t request;
            std::vector<entry_t> entry_list;
            std::string error;
            bool opened = false;
        };

        static constexpr easyvr::rectangle_t WINDOW_RECTANGLE{0u, 0u, 1220u, 780u};
        static constexpr easyvr::rectangle_t COMPUTER_RECTANGLE{20u, 72u, 118u, 40u};
        static constexpr easyvr::rectangle_t UP_RECTANGLE{146u, 72u, 72u, 40u};
        static constexpr easyvr::rectangle_t PATH_RECTANGLE{226u, 72u, 650u, 40u};
        static constexpr easyvr::rectangle_t GO_RECTANGLE{884u, 72u, 70u, 40u};
        static constexpr easyvr::rectangle_t VIEW_RECTANGLE{962u, 72u, 236u, 40u};
        static constexpr easyvr::rectangle_t NAV_RECTANGLE{20u, 124u, 246u, 568u};
        static constexpr easyvr::rectangle_t CONTENT_RECTANGLE{278u, 124u, 920u, 568u};
        static constexpr easyvr::rectangle_t STATUS_RECTANGLE{278u, 702u, 618u, 48u};
        static constexpr easyvr::rectangle_t OPEN_RECTANGLE{906u, 702u, 138u, 44u};
        static constexpr easyvr::rectangle_t REFRESH_RECTANGLE{1052u, 702u, 146u, 44u};
        static constexpr uint64_t ROW_HEIGHT = 32u;
        static constexpr uint64_t HEADER_HEIGHT = 32u;
        static constexpr uint64_t NAV_ROW_HEIGHT = 40u;
        static constexpr uint32_t COLOR_PLACEHOLDER_FILE = 0xd4deebffu;
        static constexpr uint32_t COLOR_PLACEHOLDER_FOLDER = 0xf0bc5cffu;
        static constexpr uint32_t COLOR_PLACEHOLDER_DRIVE = 0x8baacaffu;
        static constexpr uint32_t COLOR_PLACEHOLDER_DETAIL = 0x527da8ffu;
        static constexpr double WINDOW_DISTANCE = 1.2;
        static constexpr std::chrono::milliseconds CONTENT_REFRESH_INTERVAL{100};
        static constexpr std::chrono::milliseconds DOUBLE_CLICK_INTERVAL{450};
        std::shared_ptr<easyvr::button> button_computer;
        std::shared_ptr<easyvr::button> button_up;
        std::shared_ptr<easyvr::button> button_go;
        std::shared_ptr<easyvr::button> button_open;
        std::shared_ptr<easyvr::button> button_refresh;
        std::shared_ptr<easyvr::combobox> combobox_view;
        std::shared_ptr<easyvr::textbox> textbox_path;
        std::shared_ptr<easyvr::listview> listview_navigation;
        std::shared_ptr<easyvr::listview> listview_entry;
        std::shared_ptr<icon_view> iconview_entry;
        std::shared_ptr<easyvr::label> error_label;
        std::filesystem::path executable_directory;
        file_manager_language language;
        shell_catalog shell;
        std::optional<std::filesystem::path> current_directory;
        std::unordered_map<std::wstring, std::filesystem::path> association_map;
        std::unordered_map<std::wstring, file_view_mode_t> folder_view_mode_map;
        std::vector<drive_entry_t> drive_entry_list;
        std::vector<entry_t> entry_list;
        std::vector<entry_t> navigation_list;
        std::unordered_set<std::wstring> requested_icon_set;
        std::unordered_set<size_t> loaded_icon_index_set;
        std::unordered_map<uint64_t, std::shared_ptr<const drawing_image>> placeholder_icon_map;
        file_view_mode_t view_mode = file_view_mode_t::details;
        file_view_mode_t default_view_mode = file_view_mode_t::details;
        uint64_t generation = 0u;
        bool updating_view = false;
        bool updating_navigation = false;
        bool content_refresh_pending = false;
        bool initial_placement_pending = true;
        std::chrono::steady_clock::time_point last_content_refresh{};
        std::chrono::steady_clock::time_point last_content_click{};
        std::mutex shell_lock;
        std::condition_variable_any shell_condition;
        std::deque<shell_request_t> shell_request_list;
        std::vector<shell_result_t> shell_result_list;
        std::jthread shell_thread;
        std::atomic<uint64_t> active_scan_generation{0u};
        std::mutex scan_lock;
        std::condition_variable_any scan_condition;
        std::optional<scan_request_t> pending_scan;
        std::optional<scan_result_t> completed_scan;
        std::jthread scan_thread;

        std::wstring get_lowercase_text(const std::wstring &value) const;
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
        void set_error_text(const std::u32string &text);
        void load_configuration();
        void save_view_mode();
        void populate_navigation();
        void populate_content();
        void apply_view_mode();
        void show_computer();
        void show_directory(const std::filesystem::path &path);
        void refresh_location();
        void open_path(const std::filesystem::path &path);
        void open_selected_entry();
        void request_visible_icon();
        void queue_shell_request(size_t index, bool navigation);
        void process_shell_request(std::stop_token stop);
        void process_scan_request(std::stop_token stop);
        void apply_shell_result();
        void apply_scan_result();
        void refresh_pending_drive_volume();
        void button_computer_click(easyvr::event_data_t &event);
        void button_up_click(easyvr::event_data_t &event);
        void button_go_click(easyvr::event_data_t &event);
        void button_open_click(easyvr::event_data_t &event);
        void button_refresh_click(easyvr::event_data_t &event);
        void combobox_view_selection_changed(easyvr::event_data_t &event);
        void listview_navigation_selection_changed(easyvr::event_data_t &event);
        void listview_entry_row_double_click(easyvr::event_data_t &event);
        void iconview_entry_item_double_click(easyvr::event_data_t &event);
        void content_scroll_offset_changed(easyvr::event_data_t &event);
        void textbox_path_key_down(easyvr::event_data_t &event);
        void file_manager_window_shown(easyvr::control_base &source, easyvr::event_data_t &event);

    public:
        explicit file_manager_window(const std::u32string &name);
        ~file_manager_window() override;
        virtual void poll_shell_result();
        virtual void update_initial_placement();
};