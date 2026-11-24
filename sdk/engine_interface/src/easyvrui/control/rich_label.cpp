#include "rich_label.h"
#include "common/require.h"
#include "common/text_encoding.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    rich_label::rich_label(const u32string &name) : text_control(name, U"rich_label")
    {
        set_background_color(0u);
    }

    const vector<rich_text_t> &rich_label::get_rich_text_list() const
    {
        return rich_text_list;
    }

    void rich_label::set_rich_text_list(const vector<rich_text_t> &value)
    {
        auto retained_owner = get_retained_owner();

        if(value == rich_text_list)
        {
            return;
        }

        for(const auto &run : value)
        {
            convert_u32str_to_str(run.text);

            if(run.font.family)
            {
                REQUIRE(!run.font.family->empty() && (run.font.family->find(U'\0') == u32string::npos), error_key_t::font_family_invalid);
                convert_u32str_to_str(*run.font.family);
            }

            REQUIRE(!run.font.size || ((*run.font.size) > 0u), error_key_t::font_size_invalid);
        }

        auto next = value;
        rich_text_list.swap(next);
        notify_property_changed(U"rich_text_list", true, &on_rich_text_list_changed);
    }

    bool rich_label::get_multiline() const
    {
        return multiline;
    }

    void rich_label::set_multiline(bool value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = multiline;
        multiline = value;
        notify_property_changed(U"multiline", previous, multiline, &on_multiline_changed);
    }

    horizontal_alignment_t rich_label::get_horizontal_alignment() const
    {
        return horizontal_alignment;
    }

    void rich_label::set_horizontal_alignment(horizontal_alignment_t value)
    {
        REQUIRE(((value == horizontal_alignment_t::left) || (value == horizontal_alignment_t::center)) || (value == horizontal_alignment_t::right), error_key_t::property_type_mismatch, "horizontal_alignment");
        auto retained_owner = get_retained_owner();
        auto previous = horizontal_alignment;
        horizontal_alignment = value;
        notify_property_changed(U"horizontal_alignment", previous, horizontal_alignment, &on_horizontal_alignment_changed);
    }

    vertical_alignment_t rich_label::get_vertical_alignment() const
    {
        return vertical_alignment;
    }

    void rich_label::set_vertical_alignment(vertical_alignment_t value)
    {
        REQUIRE(((value == vertical_alignment_t::top) || (value == vertical_alignment_t::center)) || (value == vertical_alignment_t::bottom), error_key_t::property_type_mismatch, "vertical_alignment");
        auto retained_owner = get_retained_owner();
        auto previous = vertical_alignment;
        vertical_alignment = value;
        notify_property_changed(U"vertical_alignment", previous, vertical_alignment, &on_vertical_alignment_changed);
    }

    void rich_label::render(render_context &context) const
    {
        context.fill(context.get_rectangle(*this), get_background_color());
        auto rectangle = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);

        if(get_enabled())
        {
            context.draw_rich_text(rich_text_list, get_font(), rectangle, get_foreground_color(), multiline, horizontal_alignment, vertical_alignment);
        }
        else
        {
            auto disabled = rich_text_list;

            for(auto &run : disabled)
            {
                if(run.foreground_color)
                {
                    run.foreground_color = render_style::get_disabled_color(*run.foreground_color);
                }
            }

            context.draw_rich_text(disabled, get_font(), rectangle, render_style::get_disabled_color(get_foreground_color()), multiline, horizontal_alignment, vertical_alignment);
        }
    }
}