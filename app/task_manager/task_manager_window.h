#pragma once

#include "task_manager_window_ui.h"
#include "task_manager_language.h"
#include <easyvrui.h>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    struct listview_row_t;
    class button;
    class label;
    class listview;
    class tabcontrol;
}

class task_manager_window : public task_manager_window_ui
{
    private:
        static constexpr std::chrono::milliseconds SNAPSHOT_INTERVAL{100};
        static constexpr double MEBIBYTE_BYTE_COUNT = 1048576.0;
        static constexpr double PERCENT_SCALE = 100.0;
        static constexpr int64_t DETAIL_PAGE_INDEX = 1;
        static constexpr int64_t NO_SELECTION_INDEX = -1;
        static constexpr size_t COLUMN_APPLICATION = 0u;
        static constexpr size_t COLUMN_CPU = 1u;
        static constexpr size_t COLUMN_MEMORY = 2u;
        static constexpr size_t COLUMN_GPU = 3u;
        static constexpr size_t COLUMN_SESSION = 4u;
        static constexpr size_t COLUMN_PID = 5u;
        static constexpr size_t COLUMN_WINDOW_COUNT = 6u;

        struct window_entry_t
        {
            uint64_t session_id = 0u;
            uint64_t window_id = 0u;
        };

        struct snapshot_request_t
        {
            std::vector<easyvrui::application_snapshot_t> snapshot_list;
            std::exception_ptr error;
            bool ready = false;
            bool confirmation = false;
            bool action = false;
            bool detail_page = false;
            bool succeeded = false;
        };

        task_manager_language language;
        std::shared_ptr<snapshot_request_t> snapshot_request;
        std::chrono::steady_clock::time_point next_snapshot_refresh{};
        bool confirmation_pending = false;
        std::vector<easyvrui::application_snapshot_t> snapshot_list;
        std::vector<window_entry_t> window_entry_list;
        uint64_t total_physical_memory_bytes = 0u;
        std::optional<window_entry_t> selected_window;
        std::optional<uint64_t> selected_detail_session_id;
        std::optional<window_entry_t> confirmation_window;
        std::optional<uint64_t> confirmation_session_id;
        bool confirmation_open = false;
        size_t sort_column_index = 0u;
        bool sort_ascending = true;
        bool updating_window_list = false;
        bool updating_detail_list = false;

        void localize_column_text(easyvrui::listview &item, const std::vector<std::u32string> &text_key_list);
        static std::u32string format_memory(uint64_t byte_count);
        static int32_t compare_application(const easyvrui::application_snapshot_t &left, const easyvrui::application_snapshot_t &right, size_t column_index);
        static bool is_same_row_list(const std::vector<easyvrui::listview_row_t> &left, const std::vector<easyvrui::listview_row_t> &right);
        std::u32string format_percent(double value) const;
        std::u32string format_memory_percent(uint64_t byte_count) const;
        const easyvrui::application_snapshot_t *get_selected_application() const;
        void update_snapshot_list(std::vector<easyvrui::application_snapshot_t> value);
        void set_error_text(const std::u32string &text);
        static std::u32string format_request_error(const std::u32string &prefix, std::exception_ptr error);
        void request_snapshot(bool confirmation = false);
        void request_action(uint64_t session_id, std::optional<uint64_t> window_id, bool detail_page_selected);
        void complete_snapshot_request(const snapshot_request_t &request);
        void complete_confirmation();
        void update_window_list();
        void update_detail_list();
        void update_end_button();
        void cancel_confirmation();
        void tabcontrol_page_selection_changed(easyvrui::event_data_t &event);
        void listview_window_selection_changed(easyvrui::event_data_t &event);
        void listview_window_row_double_click(easyvrui::event_data_t &event);
        void listview_detail_selection_changed(easyvrui::event_data_t &event);
        void listview_detail_column_click(easyvrui::event_data_t &event);
        void button_end_click(easyvrui::event_data_t &event);
        void button_refresh_click(easyvrui::event_data_t &event);

    public:
        explicit task_manager_window(const std::u32string &name);
        ~task_manager_window() override;
        virtual void refresh_snapshot();
        virtual void pump_snapshot();
};