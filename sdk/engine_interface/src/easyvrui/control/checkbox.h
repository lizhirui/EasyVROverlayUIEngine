#pragma once

#include "engine_interface_api.h"
#include "text_control.h"
#include "event/event_container.h"
#include <string>

namespace easyvrui
{
    class checkbox : public text_control
    {
        private:
            static constexpr double MARK_SIZE = 20.0;
            static constexpr double MARK_MARGIN = 4.0;
            static constexpr double TEXT_GAP = 8.0;
            static constexpr double CHECK_START_X_RATIO = 0.2;
            static constexpr double CHECK_START_Y_RATIO = 0.5;
            static constexpr double CHECK_MIDDLE_X_RATIO = 0.4;
            static constexpr double CHECK_MIDDLE_Y_RATIO = 0.75;
            static constexpr double CHECK_END_X_RATIO = 0.82;
            static constexpr double CHECK_END_Y_RATIO = 0.2;
            std::u32string text;
            bool checked = false;

        protected:
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_text_changed;
            event_container<event_args_t> on_checked_changed;

            ENGINE_INTERFACE_API explicit checkbox(const std::u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual const std::u32string &get_text() const;
            ENGINE_INTERFACE_API virtual void set_text(const std::u32string &value);
            ENGINE_INTERFACE_API virtual bool get_checked() const;
            ENGINE_INTERFACE_API virtual void set_checked(bool value);
    };
}