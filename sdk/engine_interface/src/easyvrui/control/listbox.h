#pragma once

#include "engine_interface_api.h"
#include "item_control.h"
#include "render/render_context.h"
#include <cstdint>
#include <string>

namespace easyvrui
{
    using std::u32string;

    class listbox : public item_control
    {
        private:
            friend class ui_runtime;
            static constexpr uint64_t DEFAULT_ROW_HEIGHT = 30u;
            static constexpr double SCROLLBAR_WIDTH = 16.0;
            static constexpr double MINIMUM_SCROLLBAR_THUMB_HEIGHT = 24.0;

            struct scrollbar_geometry_t
            {
                render_rectangle_t track;
                render_rectangle_t thumb;
                double travel = 0.0;
                uint64_t maximum_offset = 0u;
            };

            bool scrollbar_drag = false;
            double scrollbar_drag_start_y = 0.0;
            double scrollbar_drag_start_top = 0.0;

            ENGINE_INTERFACE_API uint64_t get_visible_row_count() const;
            ENGINE_INTERFACE_API scrollbar_geometry_t get_scrollbar_geometry() const;
            ENGINE_INTERFACE_API virtual void end_scrollbar_drag();
            ENGINE_INTERFACE_API virtual bool is_scrollbar_at(double local_x, double local_y) const;
            ENGINE_INTERFACE_API virtual bool begin_scrollbar_drag(double local_x, double local_y);
            ENGINE_INTERFACE_API virtual void update_scrollbar_drag(double local_x, double local_y);

        protected:
            ENGINE_INTERFACE_API void refresh_layout() override;
            ENGINE_INTERFACE_API uint64_t get_maximum_scroll_offset() const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            ENGINE_INTERFACE_API explicit listbox(const u32string &name);
            ENGINE_INTERFACE_API bool is_blank_at(double local_left, double local_top) const override;
            ENGINE_INTERFACE_API virtual bool get_vertical_scrollbar_visible() const;
            ENGINE_INTERFACE_API void set_visible(bool value) override;
            ENGINE_INTERFACE_API void set_enabled(bool value) override;
    };
}