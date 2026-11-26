#pragma once

#include "designer_control_registry.h"
#include "design_property_map.h"
#include <json.hpp>
#include "designer_language.h"
#include "designer_image_dialog.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class designer_propertygrid_ui;

struct property_action_event_args_t
{
    std::u32string command;
};

class propertygrid : public easyvrui::container_control
{
    private:
        class property_table;
        class property_textbox;
        class checked_dropdown;
        class runtime_button;
        using writer_t = std::function<bool(const std::u32string &, design_property_value_t, const std::string &, std::u32string &)>;
        static constexpr std::size_t COLOR_DIGIT_COUNT = 8u;

        struct row_t
        {
            std::u32string name;
            design_property_value_t value;
            std::string field;
            bool read_only = false;
            bool mixed = false;
            std::vector<easyvrui::grid_value_t> choice_list;
            std::u32string action;
            bool multi_choice = false;
            design_property_value_t default_value;
            designer_value_type_t type = designer_value_type_t::text;
            designer_editor_type_t editor = designer_editor_type_t::text;
            bool can_apply = false;
            bool differs = false;

            bool operator==(const row_t &other) const = default;
        };

        static constexpr double COLOR_CELL_RESERVE = 36.0;
        static constexpr double COLOR_SWATCH_SIZE = 22.0;
        static constexpr double COLOR_SWATCH_PADDING = 6.0;
        static constexpr double COLOR_CHECKER_SIZE = 6.0;
        static constexpr uint32_t COLOR_CHECKER_DARK = 0x909090ffu;
        static constexpr uint32_t COLOR_CHECKER_LIGHT = 0xe0e0e0ffu;
        static constexpr uint64_t MINIMUM_COLUMN_WIDTH = 1u;
        static constexpr uint64_t PROPERTY_COLUMN = 0u;
        static constexpr uint64_t VALUE_COLUMN = 1u;
        static constexpr uint32_t ERROR_OUTLINE_COLOR = 0xe86a6affu;
        static constexpr uint64_t RUNTIME_BAR_HEIGHT = 32u;
        static constexpr double APPLY_BUTTON_WIDTH = 28.0;
        std::shared_ptr<uint8_t> callback_lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        designer_language language;
        std::shared_ptr<designer_propertygrid_ui> design_layout;
        std::shared_ptr<property_table> table;
        std::shared_ptr<easyvrui::textbox> text_input;
        bool text_edited = false;
        std::shared_ptr<easyvrui::combobox> choice_input;
        std::shared_ptr<easyvrui::label> runtime_status;
        std::shared_ptr<runtime_button> runtime_lock;
        std::vector<std::shared_ptr<runtime_button>> runtime_apply_button_list;
        std::function<void()> toggle_runtime_lock;
        writer_t runtime_writer;
        std::weak_ptr<easyvrui::control_base> error_tip_owner;

        struct row_editor_t
        {
            std::u32string name;
            std::string field;
            std::shared_ptr<easyvrui::control> input;
        };

        std::vector<row_editor_t> row_editor_list;
        std::vector<row_t> row_list;
        std::vector<uint64_t> source_id_list;
        writer_t writer;
        writer_t edit_writer;
        bool read_only_source = false;
        std::optional<std::size_t> edit_row;
        std::optional<std::size_t> pending_row;
        std::optional<std::size_t> error_row;
        uint64_t source_revision = 0u;
        uint64_t edit_revision = 0u;
        bool color_picker_open = false;
        bool font_picker_open = false;
        bool choice_active = false;
        bool configuring = false;
        bool cancel_requested = false;
        bool finishing = false;
        bool editor_refresh_pending = false;
        bool updating_rectangle = false;
        bool updating_column_width = false;
        uint64_t value_column_width = 0u;
        std::optional<std::size_t> select_on_click;
        std::u32string edit_error;

        nlohmann::json get_raw_value(const row_t &row) const;
        void add_property(const designer_property_t &property);
        easyvrui::grid_value_t read_cell_value(uint64_t row, uint64_t column) const;
        bool write_cell_value(std::size_t row, const easyvrui::grid_value_t &value, std::u32string &error);
        bool get_is_color_row(std::size_t row) const;
        bool get_is_action_row(std::size_t row) const;
        easyvrui::window *get_owner_window() const;
        void apply_action_value(const std::u32string &name, design_property_value_t value, const std::string &field, uint64_t revision, const writer_t &callback);
        void open_image_picker(std::size_t row);
        void open_color_picker(std::size_t row);
        void open_font_picker(std::size_t row);
        void open_datetime_picker(std::size_t row);
        uint64_t get_scrollbar_width(uint64_t height) const;
        void update_column_width(std::optional<uint64_t> changed_column = {});
        void update_editor_rectangle();
        void update_runtime_buttons();
        void place_runtime_buttons();
        void apply_runtime_row(std::size_t row);
        void disconnect_editor(easyvrui::control &input);
        void rebuild_editor_list();
        void configure_row_editor(std::size_t row, easyvrui::control &input);
        std::optional<std::size_t> get_editor_row(const easyvrui::control &input) const;
        void editor_focus_in(easyvrui::control &input);
        bool get_numeric_text_valid(std::size_t row, const std::u32string &text) const;
        bool validate_editor_text(easyvrui::textbox &input, const std::u32string &text);
        void update_error_ui();
        void report_edit_error(size_t row, std::u32string message);
        void editor_click(easyvrui::control &input);
        void activate_editor(std::size_t row);
        void request_editor(std::optional<std::size_t> row);
        void finish_editor();
        void close_editor();
        bool commit_editor();
        void table_click(easyvrui::control_input_event_args_t &event);
        void table_pointer_down(easyvrui::pointer_event_args_t &event);
        void editor_key_down(easyvrui::key_event_args_t &event);

    protected:
        virtual void render_overlay(easyvrui::render_context &context) const override;

    public:
        easyvrui::event_container<easyvrui::grid_cell_event_args_t> on_edit_failed;
        easyvrui::event_container<property_action_event_args_t> on_action_requested;

        explicit propertygrid(const std::u32string &name);
        ~propertygrid() override;
        virtual easyvrui::grid &get_table();
        virtual const easyvrui::grid &get_table() const;
        virtual easyvrui::control *get_row_editor(std::size_t row) const;
        virtual easyvrui::control *get_edit_control() const;
        virtual bool get_editing() const;
        virtual const std::u32string &get_edit_error() const;
        virtual uint64_t get_minimum_width(uint64_t height) const;
        virtual void set_rect(const easyvrui::rectangle_t &value) override;
        virtual void set_source(const std::vector<designer_property_t> &property_list, std::function<bool(const std::u32string &, design_property_value_t, const std::string &, std::u32string &)> callback, const std::vector<uint64_t> &source_list = {}, bool view_only = false);
        virtual void set_runtime_source(const std::vector<designer_property_t> &property_list, const std::vector<uint64_t> &source_list, bool locked, std::function<void()> toggle_lock, writer_t apply);
};