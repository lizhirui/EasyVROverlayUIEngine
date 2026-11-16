#include "toolbar_button.h"
#include "tooltip.h"
#include "core/ui_runtime.h"
#include "drawing_image.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace easyvrui
{
    using namespace std;

    class toolbar_button::implementation
    {
        private:
            friend class toolbar_button;
            static constexpr double ICON_PADDING = 6.0;
            static constexpr double DISABLED_OPACITY = 0.4;
            static constexpr double SEPARATOR_VERTICAL_PADDING = 6.0;
            static constexpr uint64_t SEPARATOR_WIDTH = 8u;
            shared_ptr<const drawing_image> icon;
            bool separator = false;
            u32string tooltip_text;

        public:
            implementation() = default;
    };

    uint64_t toolbar_button::get_layout_width(uint64_t extent) const
    {
        return state->separator ? min(extent, implementation::SEPARATOR_WIDTH) : extent;
    }

    toolbar_button::toolbar_button(const u32string &name) : button(name, U"toolbar_button"), state(make_unique<implementation>())
    {
    }

    toolbar_button::~toolbar_button() = default;

    bool toolbar_button::is_focusable() const
    {
        return !state->separator && button::is_focusable();
    }

    const shared_ptr<const drawing_image> &toolbar_button::get_icon() const
    {
        return state->icon;
    }

    void toolbar_button::set_icon(shared_ptr<const drawing_image> value)
    {
        auto retained = get_retained_owner();

        if(state->icon == value)
        {
            return;
        }

        state->icon = move(value);
        invalidate();
        event_data_t event{*this, {}, U"icon_changed"};
        on_icon_changed.call(*this, event);
    }

    bool toolbar_button::get_separator() const
    {
        return state->separator;
    }

    void toolbar_button::set_separator(bool value)
    {
        auto retained = get_retained_owner();

        if(state->separator == value)
        {
            return;
        }

        bool previous = state->separator;
        state->separator = value;
        get_runtime().cancel_control(get_id());
        notify_property_changed(U"separator", previous, state->separator);
    }

    const u32string &toolbar_button::get_tooltip_text() const
    {
        return state->tooltip_text;
    }

    void toolbar_button::set_tooltip_text(const u32string &value)
    {
        auto retained = get_retained_owner();
        auto previous = state->tooltip_text;
        state->tooltip_text = value;
        notify_property_changed(U"tooltip_text", previous, state->tooltip_text);
    }

    void toolbar_button::render_separator(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);

        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return;
        }

        double inset = min(implementation::SEPARATOR_VERTICAL_PADDING, rectangle.height * 0.5);
        double left = rectangle.left + (rectangle.width * 0.5);

        if(rectangle.height <= (inset * 2.0))
        {
            return;
        }

        context.push_clip(rectangle);
        context.draw_line(left, rectangle.top + inset, left, (rectangle.top + rectangle.height) - inset, render_style::NORMAL_OUTLINE_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
        context.pop_clip();
    }

    void toolbar_button::render(render_context &context) const
    {
        if(state->separator)
        {
            render_separator(context);
            return;
        }

        auto rectangle = context.get_rectangle(*this);

        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return;
        }

        bool interactive = get_enabled();
        auto ancestor = dynamic_cast<const control *>(get_parent());

        while(ancestor != nullptr)
        {
            interactive = interactive && ancestor->get_enabled();
            ancestor = dynamic_cast<const control *>(ancestor->get_parent());
        }

        bool hover = interactive && context.is_hovered(*this);
        bool focus = interactive && context.is_focused(*this);
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());

        if(hover)
        {
            context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        double width = max(0.0, rectangle.width - (implementation::ICON_PADDING * 2.0));
        double height = max(0.0, rectangle.height - (implementation::ICON_PADDING * 2.0));

        if(state->icon && ((width > 0.0) && (height > 0.0)))
        {
            double source_width = static_cast<double>(state->icon->get_width());
            double source_height = static_cast<double>(state->icon->get_height());
            double scale = min(width / source_width, height / source_height);
            double icon_width = source_width * scale;
            double icon_height = source_height * scale;
            context.draw_image(*state->icon, {rectangle.left + ((rectangle.width - icon_width) * 0.5), rectangle.top + ((rectangle.height - icon_height) * 0.5), icon_width, icon_height}, interactive ? 1.0 : implementation::DISABLED_OPACITY);
        }

        context.outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
        context.pop_clip();
    }

    void toolbar_button::render_overlay(render_context &context) const
    {
        if(!state->separator)
        {
            tooltip::render_tip(context, *this, state->tooltip_text, get_font(), get_foreground_color(), tooltip::BACKGROUND_COLOR);
        }
    }
}