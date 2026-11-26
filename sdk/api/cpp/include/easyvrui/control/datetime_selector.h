#pragma once

#include "control.h"
#include <cstdint>
#include <optional>

namespace easyvrui
{
    struct datetime_t
    {
        static constexpr int32_t MINIMUM_YEAR = 1;
        static constexpr int32_t MAXIMUM_YEAR = 9999;
        int32_t year = 1970;
        uint8_t month = 1u;
        uint8_t day = 1u;
        uint8_t hour = 0u;
        uint8_t minute = 0u;
        uint8_t second = 0u;

        bool operator==(const datetime_t &other) const = default;
        ENGINE_INTERFACE_API bool is_valid() const;
        ENGINE_INTERFACE_API uint8_t get_month_day_count() const;
    };

    ENGINE_INTERFACE_API u32string format_datetime(const datetime_t &value);

    class datetime_selector : public control
    {
        private:
            friend class ui_runtime;
            static constexpr uint64_t FIELD_WIDTH = 252u;
            static constexpr uint64_t POPUP_WIDTH = 336u;
            static constexpr uint64_t POPUP_HEIGHT = 384u;
            static constexpr int32_t MONTH_COUNT = 12;
            static constexpr int32_t WEEKDAY_COUNT = 7;
            static constexpr int32_t DATE_ROW_COUNT = 6;
            static constexpr int32_t FIRST_DATE_ROW = 2;
            static constexpr int32_t FIRST_TIME_ROW = FIRST_DATE_ROW + DATE_ROW_COUNT;
            static constexpr int32_t ACTION_ROW = FIRST_TIME_ROW + 3;
            static constexpr int32_t POPUP_ROW_COUNT = ACTION_ROW + 1;
            std::optional<datetime_t> datetime;
            datetime_t displayed_month;
            bool popup_open = false;

            static datetime_t get_local_datetime();
            rectangle_t get_popup_rectangle() const;
            int32_t get_first_weekday() const;
            std::optional<int32_t> get_time_column(double left, double top) const;
            void set_popup_open(bool value);
            void move_month(int32_t offset);
            void change_time(int32_t column, int64_t offset);
            void select_at(double left, double top);

        protected:
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_args_t> on_datetime_changed;

            ENGINE_INTERFACE_API explicit datetime_selector(const u32string &name);
            ENGINE_INTERFACE_API ~datetime_selector() override;
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual std::optional<datetime_t> get_datetime() const;
            ENGINE_INTERFACE_API virtual void set_datetime(const std::optional<datetime_t> &value);
    };
}