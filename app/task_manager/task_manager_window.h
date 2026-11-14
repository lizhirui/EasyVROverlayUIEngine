#pragma once

#include "easyvr/application_catalog.h"
#include "easyvr/control/window.h"
#include "task_manager_language.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvr
{
    struct listview_row_t;
    class button;
    class label;
    class listview;
    class messagebox;
    class tabcontrol;
}

class task_manager_window : public easyvr::window
{
    private:
        static constexpr easyvr::rectangle_t WINDOW_RECTANGLE{0u, 0u, 1000u, 700u};
        static constexpr easyvr::rectangle_t TAB_RECTANGLE{24u, 64u, 952u, 478u};
        static constexpr easyvr::rectangle_t PAGE_LIST_RECTANGLE{16u, 42u, 920u, 350u};
        static constexpr easyvr::rectangle_t PAGE_HINT_RECTANGLE{16u, 402u, 920u, 32u};
        static constexpr easyvr::rectangle_t STATUS_RECTANGLE{24u, 550u, 952u, 38u};
        static constexpr easyvr::rectangle_t END_BUTTON_RECTANGLE{24u, 610u, 220u, 48u};
        static constexpr easyvr::rectangle_t REFRESH_BUTTON_RECTANGLE{756u, 610u, 220u, 48u};
        static constexpr std::chrono::milliseconds SNAPSHOT_INTERVAL{100};
        static constexpr double WINDOW_PHYSICAL_SCALE = 1.0;
        static constexpr double WINDOW_DISTANCE = 1.2;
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
            easyvr::json response;
            bool ready = false;
            bool confirmation = false;
            bool action = false;
            bool detail_page = false;
        };

        task_manager_language language;
        std::shared_ptr<snapshot_request_t> snapshot_request;
        std::chrono::steady_clock::time_point next_snapshot_refresh{};
        bool confirmation_pending = false;
        std::vector<easyvr::application_snapshot_t> snapshot_list;
        std::vector<window_entry_t> window_entry_list;
        uint64_t total_physical_memory_bytes = 0u;
        std::optional<window_entry_t> selected_window;
        std::optional<uint64_t> selected_detail_session_id;
        std::optional<window_entry_t> confirmation_window;
        std::optional<uint64_t> confirmation_session_id;
        std::shared_ptr<easyvr::messagebox> confirmation_dialog;
        std::shared_ptr<easyvr::tabcontrol> page_tab;
        std::shared_ptr<easyvr::listview> window_list;
        std::shared_ptr<easyvr::listview> detail_list;
        std::shared_ptr<easyvr::label> window_hint;
        std::shared_ptr<easyvr::label> error_label;
        std::shared_ptr<easyvr::button> end_button;
        std::shared_ptr<easyvr::button> refresh_button;
        size_t sort_column_index = 0u;
        bool sort_ascending = true;
        bool updating_window_list = false;
        bool updating_detail_list = false;
        bool initial_placement_pending = true;

        static std::u32string format_memory(uint64_t byte_count);
        static int32_t compare_application(const easyvr::application_snapshot_t &left, const easyvr::application_snapshot_t &right, size_t column_index);
        static bool is_same_row_list(const std::vector<easyvr::listview_row_t> &left, const std::vector<easyvr::listview_row_t> &right);
        std::u32string format_percent(double value) const;
        std::u32string format_memory_percent(uint64_t byte_count) const;
        const easyvr::application_snapshot_t *get_selected_application() const;
        static std::vector<easyvr::application_snapshot_t> read_snapshot(const easyvr::json &value);
        void update_snapshot_list(std::vector<easyvr::application_snapshot_t> value);
        void set_error_text(const std::u32string &text);
        void send_snapshot_request(easyvr::json request, bool confirmation = false, bool action = false, bool detail_page = false);
        void complete_snapshot_request(const snapshot_request_t &request);
        void complete_confirmation();
        void update_window_list();
        void update_detail_list();
        void update_end_button();
        void cancel_confirmation();
        void page_tab_selection_changed(easyvr::event_data_t &event);
        void confirmation_dialog_finished(easyvr::event_data_t &event);
        void window_list_selection_changed(easyvr::event_data_t &event);
        void window_list_row_double_click(easyvr::event_data_t &event);
        void detail_list_selection_changed(easyvr::event_data_t &event);
        void detail_list_column_click(easyvr::event_data_t &event);
        void button_end_click(easyvr::event_data_t &event);
        void button_refresh_click(easyvr::event_data_t &event);
        void task_manager_window_shown(easyvr::control_base &source, easyvr::event_data_t &event);

    public:
        explicit task_manager_window(const std::u32string &name);
        ~task_manager_window() override;
        virtual void refresh_snapshot();
        virtual void pump_snapshot();
        virtual void update_initial_placement();
};