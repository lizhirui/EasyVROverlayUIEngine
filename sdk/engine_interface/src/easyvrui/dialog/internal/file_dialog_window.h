#pragma once

#include "dialog_window.h"
#include "../file_open_dialog.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    class button;
    class label;
    class listview;
    class textbox;
    class combobox;
    class shell_catalog;
    class shell_file_loader;
    struct shell_file_batch_t;
    struct listview_row_t;
    struct grid_cell_render_t;

    class file_dialog_window : public dialog_window
    {
        private:
            static constexpr uint64_t WINDOW_WIDTH = 1120u;
            static constexpr uint64_t WINDOW_HEIGHT = 752u;
            static constexpr uint64_t CONTENT_MARGIN = 36u;
            static constexpr uint64_t DIRECTORY_TOP = 76u;
            static constexpr uint64_t DIRECTORY_HEIGHT = 40u;
            static constexpr uint64_t DIRECTORY_GAP = 8u;
            static constexpr uint64_t ACTION_GAP = 12u;
            static constexpr uint64_t GO_WIDTH = 40u;
            static constexpr uint64_t UP_WIDTH = 40u;
            static constexpr uint64_t LIST_TOP = 172u;
            static constexpr uint64_t LIST_HEIGHT = 368u;
            static constexpr uint64_t PLACE_WIDTH = 224u;
            static constexpr uint64_t PLACE_GAP = 16u;
            static constexpr uint64_t FILENAME_TOP = 568u;
            static constexpr uint64_t FILENAME_HEIGHT = 40u;
            static constexpr uint64_t CONFIRM_WIDTH = 128u;
            static constexpr uint64_t CANCEL_WIDTH = 128u;
            static constexpr uint64_t STATUS_TOP = 684u;
            static constexpr uint64_t STATUS_HEIGHT = 28u;
            static constexpr uint64_t FIELD_LABEL_WIDTH = 192u;
            static constexpr uint64_t COLUMN_SCROLLBAR_RESERVE = 16u;
            static constexpr uint64_t ROW_HEIGHT = 40u;
            static constexpr uint64_t HEADER_HEIGHT = 40u;
            std::unique_ptr<shell_catalog> catalog;
            std::unique_ptr<shell_file_loader> loader;
            std::shared_ptr<std::vector<listview_row_t>> entry_row_cache;
            std::shared_ptr<std::vector<listview_row_t>> place_row_cache;
            uint64_t entry_generation = 0u;
            uint64_t place_generation = 0u;
            uint64_t visible_subscription = 0u;
            uint64_t closed_subscription = 0u;
            uint64_t disposed_subscription = 0u;
            bool loading_status_active = false;
            bool directory_loading = false;
            static constexpr uint64_t NAVIGATION_GAP = 8u;
            static constexpr uint64_t NAVIGATION_ICON_SIZE = 20u;
            static constexpr char32_t NAVIGATION_FONT[] = U"Segoe MDL2 Assets";
            static constexpr char32_t BACK_ICON[] = U"\ue72b";
            static constexpr char32_t FORWARD_ICON[] = U"\ue72a";
            static constexpr char32_t UP_ICON[] = U"\ue74a";
            static constexpr char32_t GO_ICON[] = U"\ue72a";
            std::function<void(const std::filesystem::path &)> directory_changed;
            std::function<void(std::size_t)> filter_index_changed;
            std::filesystem::path current_directory;
            std::vector<std::filesystem::path> directory_history;
            std::size_t directory_history_index = 0u;
            std::u32string selected_path;
            std::vector<std::filesystem::path> entry_path_list;
            std::vector<std::size_t> entry_display_index_list;
            std::vector<file_filter_t> filter_list;
            std::size_t filter_index = 0u;
            bool synchronizing_filter = false;
            std::shared_ptr<combobox> filter_combobox;
            std::vector<std::filesystem::path> place_path_list;
            std::shared_ptr<textbox> directory_textbox;
            std::shared_ptr<textbox> filename_textbox;
            std::shared_ptr<listview> place_listview;
            std::shared_ptr<listview> entry_listview;
            std::shared_ptr<label> status_label;
            std::shared_ptr<button> button_back;
            std::shared_ptr<button> button_forward;
            std::shared_ptr<button> button_up;
            std::shared_ptr<button> button_go;
            std::shared_ptr<button> button_confirm;
            std::shared_ptr<button> button_cancel;

            void filter_combobox_selection_changed();
            bool is_filter_match(const std::filesystem::path &value) const;
            void reload_filter();
            void apply_loader_batch(const shell_file_batch_t &batch);
            void cancel_loading();
            void file_dialog_visible_changed();
            void render_list_cell(render_context &context, const grid_cell_render_t &cell, const listview &item) const;
            void textbox_key_down(event_data_t &event, bool directory);
            void filename_textbox_text_changed();
            void refresh_navigation_button();
            void navigate_history(std::size_t index);
            void button_back_click();
            void button_forward_click();
            void configure_navigation_button(button &item, const std::u32string &glyph, const std::u32string &text);
            void button_up_click();
            void button_go_click();
            void button_confirm_click();
            void button_cancel_click();
            void place_listview_selection_changed();
            void entry_listview_double_click();
            std::filesystem::path get_file_path_from_text() const;
            std::filesystem::path get_entry_path(int64_t row) const;
            bool refresh_entry_list(const std::filesystem::path &directory);

        protected:
            virtual void entry_listview_selection_changed();
            virtual bool try_confirm_selection();
            void configure_multi_select(bool value);
            std::vector<std::filesystem::path> get_selected_file_list() const;
            file_dialog_window(const std::u32string &name, const std::u32string &title, const std::u32string &action_text);
            void set_status_text(const std::u32string &value);
            void confirm_file_choice();
            virtual void reset_file_choice();
            virtual std::filesystem::path prepare_file_path(const std::filesystem::path &value) const;
            virtual bool accept_file_path(const std::filesystem::path &value) = 0;

        public:
            ~file_dialog_window() override;
            void set_navigation_callback(const std::function<void(const std::filesystem::path &)> &directory, const std::function<void(std::size_t)> &filter);
            void notify_navigation_state() const;
            std::u32string get_directory() const;
            bool set_directory(const std::u32string &value);
            const std::u32string &get_filename() const;
            void set_filename(const std::u32string &value);
            void set_confirm_text(const std::u32string &value);
            const std::u32string &get_selected_path() const;
            const std::u32string &get_status_text() const;
            bool get_loading() const;
            const std::vector<file_filter_t> &get_filter_list() const;
            void set_filter_list(const std::vector<file_filter_t> &value);
            std::size_t get_filter_index() const;
            void set_filter_index(std::size_t value);
    };
}