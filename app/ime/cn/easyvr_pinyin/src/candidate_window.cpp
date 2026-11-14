#include "candidate_window.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/common/value.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/reference_object.h"
#include "easyvr/geometry/vec3.h"
#include "easyvr/render/render_context.h"
#include "easyvr/render/render_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

using namespace std;

class candidate_window::candidate_button : public easyvr::button
{
    private:
        bool selected = false;

    public:
        explicit candidate_button(const u32string &name) : button(name)
        {
        }

        void set_selected(bool value)
        {
            selected = value;
            set_background_color(selected ? easyvr::render_style::SELECTED_ITEM_BACKGROUND_COLOR : CANDIDATE_BACKGROUND_COLOR);
        }

        void render(easyvr::render_context &context) const override
        {
            if(!selected || !get_enabled())
            {
                button::render(context);
                return;
            }

            const auto RECTANGLE = context.get_rectangle(*this);
            context.fill(RECTANGLE, get_background_color());
            const auto INSIDE = easyvr::render_context::get_inset_rectangle(RECTANGLE, easyvr::render_style::BUTTON_HORIZONTAL_PADDING, easyvr::render_style::BUTTON_HORIZONTAL_PADDING);
            context.draw_text(get_text(), get_font(), INSIDE, get_foreground_color(), true);
            const bool FOCUS = context.is_focused(*this);
            const bool HOVER = context.is_hovered(*this);
            context.outline(RECTANGLE, FOCUS ? easyvr::render_style::FOCUSED_OUTLINE_COLOR : (HOVER ? easyvr::render_style::HOVERED_OUTLINE_COLOR : easyvr::render_style::NORMAL_OUTLINE_COLOR), FOCUS ? easyvr::render_style::FOCUSED_OUTLINE_THICKNESS : easyvr::render_style::NORMAL_OUTLINE_THICKNESS);
        }
};

easyvr::font_t candidate_window::get_candidate_font() const
{
    easyvr::font_t result;
    result.family = configuration.font_family;
    result.size = FONT_SIZE;
    return result;
}

void candidate_window::candidate_button_click(size_t index)
{
    if(active && candidate_handler)
    {
        candidate_handler(index);
    }
}

void candidate_window::page_button_click(bool backward)
{
    if(active && page_handler)
    {
        page_handler(backward);
    }
}

void candidate_window::button_mode_click()
{
    if(active && ascii_handler)
    {
        ascii_handler(!ascii_mode);
    }
}

void candidate_window::build_header()
{
    label_preedit = make_shared<preedit_label>(U"label_preedit");
    label_preedit->set_rect(easyvr::rectangle_t{EDGE_INSET, 0u, PANEL_WIDTH - ((MODE_WIDTH + (PAGE_WIDTH * PAGE_BUTTON_COUNT)) + (EDGE_INSET * INSET_SIDE_COUNT)), ROW_HEIGHT});
    label_preedit->set_font(get_candidate_font());
    label_preedit->set_foreground_color(TEXT_COLOR);
    label_preedit->set_background_color(PANEL_BACKGROUND_COLOR);
    get_control_list().add(label_preedit);
    button_mode = make_shared<easyvr::button>(U"button_mode");
    button_mode->set_rect(easyvr::rectangle_t{PANEL_WIDTH - (MODE_WIDTH + (PAGE_WIDTH * PAGE_BUTTON_COUNT)), 0u, MODE_WIDTH, ROW_HEIGHT});
    button_mode->set_text(configuration.native_mode_text);
    button_mode->set_font(get_candidate_font());
    button_mode->set_foreground_color(TEXT_COLOR);
    button_mode->set_background_color(CANDIDATE_BACKGROUND_COLOR);

    button_mode->on_click += [this](easyvr::control_base &, easyvr::event_data_t &)
    {
        button_mode_click();
    };

    get_control_list().add(button_mode);
    button_previous = make_shared<easyvr::button>(U"button_previous");
    button_previous->set_rect(easyvr::rectangle_t{PANEL_WIDTH - (PAGE_WIDTH * PAGE_BUTTON_COUNT), 0u, PAGE_WIDTH, ROW_HEIGHT});
    button_previous->set_text(translation_table.get_text(LANGUAGE_KEY_IME_PREVIOUS_PAGE));
    button_previous->set_font(get_candidate_font());
    button_previous->set_foreground_color(TEXT_COLOR);
    button_previous->set_background_color(CANDIDATE_BACKGROUND_COLOR);

    button_previous->on_click += [this](easyvr::control_base &, easyvr::event_data_t &)
    {
        page_button_click(true);
    };

    get_control_list().add(button_previous);
    button_next = make_shared<easyvr::button>(U"button_next");
    button_next->set_rect(easyvr::rectangle_t{PANEL_WIDTH - PAGE_WIDTH, 0u, PAGE_WIDTH, ROW_HEIGHT});
    button_next->set_text(translation_table.get_text(LANGUAGE_KEY_IME_NEXT_PAGE));
    button_next->set_font(get_candidate_font());
    button_next->set_foreground_color(TEXT_COLOR);
    button_next->set_background_color(CANDIDATE_BACKGROUND_COLOR);

    button_next->on_click += [this](easyvr::control_base &, easyvr::event_data_t &)
    {
        page_button_click(false);
    };

    get_control_list().add(button_next);
}

void candidate_window::refresh_candidate_list(size_t count)
{
    for(size_t index = count;index < candidate_button_list.size();index++)
    {
        candidate_button_list[index]->hide();
    }

    while(candidate_button_list.size() < count)
    {
        size_t index = candidate_button_list.size();
        auto button_candidate = make_shared<candidate_button>(U"button_candidate_" + easyvr::convert_str_to_u32str(to_string(index)));
        button_candidate->set_font(get_candidate_font());
        button_candidate->set_foreground_color(TEXT_COLOR);
        button_candidate->set_background_color(CANDIDATE_BACKGROUND_COLOR);

        button_candidate->on_click += [this, index](easyvr::control_base &, easyvr::event_data_t &)
        {
            candidate_button_click(index);
        };

        get_control_list().add(button_candidate);
        candidate_button_list.push_back(button_candidate);
    }

    for(size_t index = 0u;index < count;index++)
    {
        candidate_button_list[index]->show();
    }
}

candidate_window::candidate_window(candidate_window_configuration_t config) : window(U"__rime_candidates"), configuration(move(config))
{
    set_title(configuration.title);
    set_show_title_bar(false);
    set_show_close_button(false);
    set_tracking_mode_set({});
    set_reference_object(easyvr::reference_object_t{easyvr::reference_object_type_t::input_ui, 0u});
    set_auxiliary(true);
    set_movable(false);
    set_resizable(false);
    set_curvature_adjustable(false);
    set_rect(easyvr::rectangle_t{0u, 0u, PANEL_WIDTH, PANEL_HEIGHT});
    set_position(easyvr::vec3_t{0.0, 0.0, 0.0});
    set_background_color(PANEL_BACKGROUND_COLOR);
    build_header();
    set_context(input_context_t{}, false);
}

candidate_window::~candidate_window()
{
    button_mode->on_click.clear();
    button_previous->on_click.clear();
    button_next->on_click.clear();

    for(const auto &button_candidate : candidate_button_list)
    {
        button_candidate->on_click.clear();
    }
}

void candidate_window::set_action_handler(function<void(size_t)> select_handler, function<void(bool)> change_page_handler, function<void(bool)> change_ascii_handler)
{
    candidate_handler = move(select_handler);
    page_handler = move(change_page_handler);
    ascii_handler = move(change_ascii_handler);
}

void candidate_window::set_input_state(const easyvr::input_ui_state_t &state)
{
    active = state.active && state.rectangle.has_value();

    if(active)
    {
        set_position(easyvr::vec3_t{0.0, 0.0, 0.0});
        show();
    }
    else
    {
        hide();
    }
}

void candidate_window::set_context(const input_context_t &context, bool use_ascii)
{
    auto guard = get_change_guard();
    ascii_mode = use_ascii;
    button_mode->set_text(ascii_mode ? ASCII_MODE_TEXT : configuration.native_mode_text);
    button_previous->set_enabled((context.page > 0u) && !context.candidate_list.empty());
    button_next->set_enabled(!context.is_last_page && !context.candidate_list.empty());
    label_preedit->set_context(context, ascii_mode ? ASCII_MODE_TEXT : configuration.empty_preedit_text);
    refresh_candidate_list(context.candidate_list.size());
    set_size(PANEL_WIDTH, context.candidate_list.empty() ? ROW_HEIGHT : PANEL_HEIGHT);
    long double total_weight = 0.0L;

    for(const input_candidate_t &candidate : context.candidate_list)
    {
        long double candidate_weight = (static_cast<long double>(candidate.text.size()) + static_cast<long double>(candidate.comment.size())) + static_cast<long double>(CANDIDATE_LABEL_WEIGHT);
        total_weight += max(static_cast<long double>(MINIMUM_CANDIDATE_WEIGHT), candidate_weight);
    }

    uint64_t left = EDGE_INSET;
    uint64_t available_width = PANEL_WIDTH - (EDGE_INSET * INSET_SIDE_COUNT);
    long double consumed_weight = 0.0L;

    for(size_t index = 0u;index < context.candidate_list.size();index++)
    {
        const auto &candidate = context.candidate_list[index];
        long double candidate_weight = (static_cast<long double>(candidate.text.size()) + static_cast<long double>(candidate.comment.size())) + static_cast<long double>(CANDIDATE_LABEL_WEIGHT);
        consumed_weight += max(static_cast<long double>(MINIMUM_CANDIDATE_WEIGHT), candidate_weight);
        long double proportional_width = (static_cast<long double>(available_width) * consumed_weight) / total_weight;
        uint64_t right = EDGE_INSET + static_cast<uint64_t>(min(static_cast<long double>(available_width), proportional_width));
        u32string text = (easyvr::convert_str_to_u32str(to_string(index + size_t{1u})) + U". ") + candidate.text;

        if(!candidate.comment.empty())
        {
            text += U" " + candidate.comment;
        }

        candidate_button_list[index]->set_rect(easyvr::rectangle_t{left, ROW_HEIGHT, right - left, ROW_HEIGHT});
        candidate_button_list[index]->set_text(text);
        candidate_button_list[index]->set_selected(context.highlight_candidate && (index == context.selected_candidate));
        left = right;
    }
}