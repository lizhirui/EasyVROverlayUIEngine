#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "text_editor.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace easyvr
{
    class numericupdown : public text_control
    {
        private:
            friend class control_access;
            friend class ui_runtime;
            static constexpr double ARROW_WIDTH = 28.0;
            static constexpr double ARROW_SIZE = 5.0;
            static constexpr size_t FOCUS_TARGET_EDITOR = 0u;
            static constexpr size_t FOCUS_TARGET_UP = 1u;
            static constexpr size_t FOCUS_TARGET_DOWN = 2u;
            static constexpr size_t FOCUS_TARGET_COUNT = 3u;
            static constexpr double DEFAULT_MAXIMUM = 100.0;
            static constexpr uint32_t MAX_DECIMAL_PLACES = 17u;
            std::u32string edit_text;
            text_editor editor;
            double value = 0.0;
            double minimum = 0.0;
            double maximum = DEFAULT_MAXIMUM;
            double step = 1.0;
            uint32_t decimal_places = 0u;

            std::u32string format_value() const;
            void set_edit_text(const std::u32string &text);
            void commit_edit();

        protected:
            ENGINE_INTERFACE_API size_t get_focus_target_count() const override;
            ENGINE_INTERFACE_API virtual size_t get_focus_target_at(double left, double top) const;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API text_editor *get_editor() override;
            ENGINE_INTERFACE_API const text_editor *get_editor() const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_data_t &> on_value_changed;
            event_container<event_data_t &> on_minimum_changed;
            event_container<event_data_t &> on_maximum_changed;
            event_container<event_data_t &> on_step_changed;
            event_container<event_data_t &> on_decimal_places_changed;

            ENGINE_INTERFACE_API explicit numericupdown(const std::u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual double get_value() const;
            ENGINE_INTERFACE_API virtual void set_value(double next);
            ENGINE_INTERFACE_API virtual double get_minimum() const;
            ENGINE_INTERFACE_API virtual void set_minimum(double next);
            ENGINE_INTERFACE_API virtual double get_maximum() const;
            ENGINE_INTERFACE_API virtual void set_maximum(double next);
            ENGINE_INTERFACE_API virtual double get_step() const;
            ENGINE_INTERFACE_API virtual void set_step(double next);
            ENGINE_INTERFACE_API virtual uint32_t get_decimal_places() const;
            ENGINE_INTERFACE_API virtual void set_decimal_places(uint32_t next);

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"value", &numericupdown::get_value, &numericupdown::set_value);
                callback(U"minimum", &numericupdown::get_minimum, &numericupdown::set_minimum);
                callback(U"maximum", &numericupdown::get_maximum, &numericupdown::set_maximum);
                callback(U"step", &numericupdown::get_step, &numericupdown::set_step);
                callback(U"decimal_places", &numericupdown::get_decimal_places, &numericupdown::set_decimal_places);
            }
    };
}