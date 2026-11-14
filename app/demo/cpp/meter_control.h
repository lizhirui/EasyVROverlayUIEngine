#pragma once

#include "easyvr/common/value.h"
#include "easyvr/control/control.h"
#include <cstdint>
#include <string>
#include <unordered_set>

class meter_control : public easyvr::control
{
    private:
        static constexpr double INITIAL_VALUE = 0.5;
        static constexpr double CONTENT_INSET = 6.0;
        static constexpr double KEYBOARD_STEP = 0.05;
        static constexpr double PERCENTAGE_SCALE = 100.0;
        static constexpr uint32_t FILL_COLOR = 0x316b9affu;
        static constexpr uint32_t TEXT_COLOR = 0xffffffffu;
        double value = INITIAL_VALUE;
        easyvr::font_t font;
        std::unordered_set<std::u32string> active_pointer_set;

        void update_pointer_value(const easyvr::event_data_t &event);

    protected:
        void render(easyvr::render_context &context) const override;
        void process_input(easyvr::event_data_t &event) override;

    public:
        explicit meter_control(const std::u32string &name);
        virtual double get_value() const;
        virtual void set_value(double new_value);
        bool is_focusable() const override;
};