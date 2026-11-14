#pragma once

#include "designer_control_registry.h"
#include "designer_language.h"
#include "designer_image_dialog.h"
#include "easyvr/control/grid.h"
#include "easyvr/control/container_control.h"
#include "easyvr/control/combobox.h"
#include "easyvr/control/textbox.h"
#include "easyvr/control/tooltip.h"
#include "easyvr/common/value.h"
#include "easyvr/dialog/color_dialog.h"
#include "easyvr/dialog/font_dialog.h"
#include "easyvr/dialog/file_open_dialog.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class propertygrid : public easyvr::container_control
{
    private:
        class property_table;
        class property_textbox;
        class checked_dropdown;
        using writer_t = std::function<bool(const std::u32string &, easyvr::property_value, const std::string &, std::u32string &)>;
        static constexpr std::size_t COLOR_DIGIT_COUNT = 8u;

        struct row_t
        {
            std::u32string name;
            easyvr::property_value value;
            std::string field;
            bool read_only = false;
            bool mixed = false;
            std::vector<easyvr::grid_value_t> choice_list;
            std::u32string action;
            bool multi_choice = false;
            easyvr::property_value default_value;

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
        static constexpr uint64_t PROPERTY_COLUMN_WIDTH = 264u;
        static constexpr uint64_t VALUE_COLUMN_WIDTH = 220u;
        static constexpr uint32_t ERROR_OUTLINE_COLOR = 0xe86a6affu;
        std::shared_ptr<uint8_t> callback_lifetime = std::make_shared<uint8_t>(uint8_t{0u});
        designer_language language;
        std::shared_ptr<easyvr::grid> table;
        std::shared_ptr<easyvr::tooltip> error_tip;
        std::shared_ptr<easyvr::textbox> text_input;
        std::shared_ptr<easyvr::combobox> choice_input;
        std::shared_ptr<easyvr::color_dialog> color_picker;
        std::shared_ptr<easyvr::font_dialog> font_picker;
        std::shared_ptr<designer_image_dialog> image_picker;

        struct row_editor_t
        {
            std::u32string name;
            std::string field;
            std::shared_ptr<easyvr::control> input;
        };

        std::vector<row_editor_t> row_editor_list;
        std::vector<row_t> row_list;
        std::vector<uint64_t> source_id_list;
        writer_t writer;
        writer_t edit_writer;
        std::optional<std::size_t> edit_row;
        std::optional<std::size_t> pending_row;
        std::optional<std::size_t> error_row;
        uint64_t source_revision = 0u;
        uint64_t edit_revision = 0u;
        bool choice_active = false;
        bool configuring = false;
        bool cancel_requested = false;
        bool finishing = false;
        bool editor_refresh_pending = false;
        bool updating_rectangle = false;
        bool updating_column_width = false;
        uint64_t value_column_width = VALUE_COLUMN_WIDTH;
        std::optional<std::size_t> select_on_click;
        std::u32string edit_error;

        easyvr::json get_raw_value(const row_t &row) const;
        void add_property(const designer_property_t &property);
        easyvr::grid_value_t read_cell_value(uint64_t row, uint64_t column) const;
        bool write_cell_value(std::size_t row, const easyvr::grid_value_t &value, std::u32string &error);
        bool get_is_color_row(std::size_t row) const;
        easyvr::window *get_owner_window() const;
        void apply_action_value(const std::u32string &name, easyvr::property_value value, const std::string &field, uint64_t revision, const writer_t &callback);
        void open_image_picker(std::size_t row);
        void open_color_picker(std::size_t row);
        void open_font_picker(std::size_t row);
        uint64_t get_scrollbar_width(uint64_t height) const;
        void update_column_width(std::optional<uint64_t> changed_column = {});
        void update_editor_rectangle();
        void disconnect_editor(easyvr::control &input);
        void rebuild_editor_list();
        void configure_row_editor(std::size_t row, easyvr::control &input);
        std::optional<std::size_t> get_editor_row(const easyvr::control &input) const;
        void editor_focus_in(easyvr::control &input);
        bool get_numeric_text_valid(std::size_t row, const std::u32string &text) const;
        bool validate_editor_text(easyvr::textbox &input, const std::u32string &text);
        void update_error_ui();
        void editor_click(easyvr::control &input);
        void activate_editor(std::size_t row);
        void request_editor(std::optional<std::size_t> row);
        void finish_editor();
        void close_editor();
        bool commit_editor();
        void table_click(easyvr::event_data_t &event);
        void table_pointer_down(easyvr::event_data_t &event);
        void editor_key_down(easyvr::event_data_t &event);

    protected:
        virtual void render_overlay(easyvr::render_context &context) const override;

    public:
        easyvr::event_container<easyvr::event_data_t &> on_edit_failed;
        easyvr::event_container<easyvr::event_data_t &> on_action_requested;

        explicit propertygrid(const std::u32string &name);
        ~propertygrid() override;
        virtual easyvr::grid &get_table();
        virtual const easyvr::grid &get_table() const;
        virtual easyvr::control *get_row_editor(std::size_t row) const;
        virtual easyvr::control *get_edit_control() const;
        virtual bool get_editing() const;
        virtual const std::u32string &get_edit_error() const;
        virtual uint64_t get_minimum_width(uint64_t height) const;
        virtual void set_rect(const easyvr::rectangle_t &value) override;
        virtual void set_source(const std::vector<designer_property_t> &property_list, std::function<bool(const std::u32string &, easyvr::property_value, const std::string &, std::u32string &)> callback, const std::vector<uint64_t> &source_list = {});
};