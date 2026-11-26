#pragma once

#include "task_manager_window_ui.h"
#include "task_manager_language.h"
#include "driver/gpu_usage.h"
#include <easyvrui.h>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    class button;
    class label;
    class listview;
    class tabcontrol;
}

class task_manager_window : public task_manager_window_ui
{
    private:
        class listview_access;
        static constexpr std::chrono::milliseconds SNAPSHOT_INTERVAL{100};
        static constexpr double MEBIBYTE_BYTE_COUNT = 1048576.0;
        static constexpr double PERCENT_SCALE = 100.0;
        static constexpr int64_t WINDOW_PAGE_INDEX = 0;
        static constexpr int64_t DETAIL_PAGE_INDEX = 1;
        static constexpr int64_t GPU_PAGE_INDEX = 2;
        static constexpr size_t GPU_HIGH_LOAD_PID_COUNT = 60u;
        static constexpr uint32_t GPU_HIGH_LOAD_COLOR = 0xffa64dffu;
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
            bool manual = false;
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
        bool manual_snapshot_pending = false;
        std::u32string last_snapshot_error;
        gpu_usage gpu_sampler;
        gpu_snapshot_t gpu_snapshot;
        std::vector<gpu_process_t> gpu_row_list;
        gpu_column_t gpu_sort_column = gpu_column_t::dedicated;
        bool gpu_sort_ascending = false;
        bool gpu_grouped = false;
        bool updating_gpu = false;
        bool gpu_snapshot_ready = false;
        bool gpu_failed = false;

        void localize_column_text(easyvrui::listview &item, const std::vector<std::u32string> &text_key_list);
        static std::u32string format_memory(uint64_t byte_count);
        static std::u32string get_gpu_process_name(const gpu_process_t &process);
        static int32_t compare_application(const easyvrui::application_snapshot_t &left, const easyvrui::application_snapshot_t &right, size_t column_index);
        static void update_item_list(easyvrui::listview &view, std::vector<std::pair<std::u32string, std::vector<std::u32string>>> value);
        std::u32string format_percent(double value) const;
        std::u32string format_memory_percent(uint64_t byte_count) const;
        const easyvrui::application_snapshot_t *get_selected_application() const;
        void update_snapshot_list(std::vector<easyvrui::application_snapshot_t> value);
        void show_task_error(const std::u32string &text);
        void report_snapshot_error(const std::u32string &text, bool manual);
        static std::u32string format_request_error(const std::u32string &prefix, std::exception_ptr error);
        void request_snapshot(bool confirmation, bool manual);
        void request_action(uint64_t session_id, std::optional<uint64_t> window_id, bool detail_page_selected);
        void complete_snapshot_request(const snapshot_request_t &request);
        void complete_confirmation();
        void update_window_list();
        void update_detail_list();
        void update_end_button();
        void cancel_confirmation();
        void tabcontrol_page_selection_changed(easyvrui::event_args_t &event);
        void listview_window_selection_changed(easyvrui::event_args_t &event);
        void listview_window_row_double_click(easyvrui::listview_item_event_args_t &event);
        void listview_detail_selection_changed(easyvrui::event_args_t &event);
        void listview_detail_column_click(easyvrui::listview_column_event_args_t &event);
        void button_end_click(easyvrui::event_args_t &event);
        void button_refresh_click(easyvrui::event_args_t &event);
        bool is_gpu_page_selected() const;
        const gpu_adapter_t *get_gpu_adapter() const;
        const gpu_process_t *get_gpu_process() const;
        void update_gpu_columns();
        void update_gpu_adapter_list(gpu_snapshot_t value);
        void update_gpu_row_list();
        void poll_gpu_snapshot();
        void end_gpu_process();

    public:
        explicit task_manager_window(const std::u32string &name);
        ~task_manager_window() override;
        virtual void refresh_snapshot();
        virtual void pump_snapshot();
};