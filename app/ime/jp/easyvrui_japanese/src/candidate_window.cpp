#include "candidate_window.h"
#include "application_support.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

using namespace std;

class candidate_window::candidate_button : public easyvrui::button
{
    private:
        bool selected = false;
        uint32_t normal_background_color;

    protected:
        void render(easyvrui::render_context &context) const override
        {
            if(!selected || !get_enabled())
            {
                button::render(context);
                return;
            }

            const auto RECTANGLE = context.get_rectangle(*this);
            context.fill(RECTANGLE, get_background_color());
            const auto INSIDE = easyvrui::render_context::get_inset_rectangle(RECTANGLE, easyvrui::render_style::BUTTON_HORIZONTAL_PADDING, easyvrui::render_style::BUTTON_HORIZONTAL_PADDING);
            context.draw_text(get_text(), get_font(), INSIDE, get_foreground_color(), true);
            const bool FOCUS = context.is_focused(*this);
            const bool HOVER = context.is_hovered(*this);
            context.outline(RECTANGLE, FOCUS ? easyvrui::render_style::FOCUSED_OUTLINE_COLOR : (HOVER ? easyvrui::render_style::HOVERED_OUTLINE_COLOR : easyvrui::render_style::NORMAL_OUTLINE_COLOR), FOCUS ? easyvrui::render_style::FOCUSED_OUTLINE_THICKNESS : easyvrui::render_style::NORMAL_OUTLINE_THICKNESS);
        }

    public:
        candidate_button(const u32string &name, uint32_t background) : button(name), normal_background_color(background)
        {
            set_background_color(background);
        }

        void set_selected(bool value)
        {
            selected = value;
            set_background_color(selected ? easyvrui::render_style::SELECTED_ITEM_BACKGROUND_COLOR : normal_background_color);
        }
};

easyvrui::font_t candidate_window::get_candidate_font() const
{
    auto result = button_mode->get_font();
    result.family = configuration.font_family;
    return result;
}

void candidate_window::candidate_button_click(size_t index)
{
    if((active && candidate_handler) && (index < candidate_button_list.size()))
    {
        auto source = candidate_button_list[index];
        source->set_tooltip_text({});

        try
        {
            candidate_handler(index);
        }
        catch(const exception &)
        {
            source->set_tooltip_text(translation_table.get_text(U"ime_action_failed"));
        }
    }
}

void candidate_window::page_button_click(bool backward)
{
    if(active && page_handler)
    {
        auto source = backward ? button_previous : button_next;
        source->set_tooltip_text({});

        try
        {
            page_handler(backward);
        }
        catch(const exception &)
        {
            source->set_tooltip_text(translation_table.get_text(U"ime_action_failed"));
        }
    }
}

void candidate_window::button_mode_click()
{
    if(active && ascii_handler)
    {
        button_mode->set_tooltip_text({});

        try
        {
            ascii_handler(!ascii_mode);
        }
        catch(const exception &)
        {
            button_mode->set_tooltip_text(translation_table.get_text(U"ime_action_failed"));
        }
    }
}

void candidate_window::initialize_header()
{
    expanded_height = get_rect().height;
    label_preedit = make_shared<preedit_label>(U"label_preedit");
    label_preedit->set_rect(blank_label_preedit->get_rect());
    label_preedit->set_font(get_candidate_font());
    label_preedit->set_foreground_color(button_mode->get_foreground_color());
    label_preedit->set_background_color(get_background_color());
    size_t label_index = get_control_list().get_index(*blank_label_preedit);
    auto label_slot = get_control_list().remove(*blank_label_preedit);
    label_slot->dispose();
    get_control_list().insert(label_index, label_preedit);
    candidate_rectangle = blank_candidate_area->get_rect();
    auto candidate_slot = get_control_list().remove(*blank_candidate_area);
    candidate_slot->dispose();

    if(button_mode->get_font().family != configuration.font_family)
    {
        label_preedit->set_font(get_candidate_font());
        button_mode->set_font(get_candidate_font());
        button_previous->set_font(get_candidate_font());
        button_next->set_font(get_candidate_font());
    }

    button_previous->set_text(translation_table.get_text(LANGUAGE_KEY_IME_PREVIOUS_PAGE));
    button_next->set_text(translation_table.get_text(LANGUAGE_KEY_IME_NEXT_PAGE));

    button_mode->on_click += [this](easyvrui::control_base &, easyvrui::event_args_t &)
    {
        button_mode_click();
    };

    button_previous->on_click += [this](easyvrui::control_base &, easyvrui::event_args_t &)
    {
        page_button_click(true);
    };

    button_next->on_click += [this](easyvrui::control_base &, easyvrui::event_args_t &)
    {
        page_button_click(false);
    };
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
        auto button_candidate = make_shared<candidate_button>(U"button_candidate_" + japanese_ime_support::convert_str_to_u32str(to_string(index)), button_mode->get_background_color());
        button_candidate->set_font(get_candidate_font());
        button_candidate->set_foreground_color(button_mode->get_foreground_color());

        button_candidate->on_click += [this, index](easyvrui::control_base &, easyvrui::event_args_t &)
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

candidate_window::candidate_window(candidate_window_configuration_t config) : japanese_candidate_ui(U"__rime_candidates"), configuration(move(config))
{
    initialize_header();
    set_auxiliary(true);
    set_title(configuration.title);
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

void candidate_window::update_visibility()
{
    bool show_candidate = active && (!physical || composing);

    if(show_candidate == get_visible())
    {
        return;
    }

    if(show_candidate)
    {
        set_position(easyvrui::vec3_t{0.0, 0.0, 0.0});
        show();
    }
    else
    {
        hide();
    }
}

void candidate_window::set_input_state(const easyvrui::input_ui_state_t &state)
{
    active = state.active && state.rectangle.has_value();
    physical = state.physical;
    update_visibility();
}

void candidate_window::set_context(const input_context_t &context, bool use_ascii)
{
    auto retained_owner = get_retained_owner();
    ascii_mode = use_ascii;
    button_mode->set_text(ascii_mode ? ASCII_MODE_TEXT : configuration.native_mode_text);
    button_previous->set_enabled((context.page > 0u) && !context.candidate_list.empty());
    button_next->set_enabled(!context.is_last_page && !context.candidate_list.empty());
    label_preedit->set_context(context, ascii_mode ? ASCII_MODE_TEXT : configuration.empty_preedit_text);
    refresh_candidate_list(context.candidate_list.size());
    set_size(get_rect().width, context.candidate_list.empty() ? label_preedit->get_rect().height : expanded_height);
    long double total_weight = 0.0L;

    for(const input_candidate_t &candidate : context.candidate_list)
    {
        long double candidate_weight = (static_cast<long double>(candidate.text.size()) + static_cast<long double>(candidate.comment.size())) + static_cast<long double>(CANDIDATE_LABEL_WEIGHT);
        total_weight += max(static_cast<long double>(MINIMUM_CANDIDATE_WEIGHT), candidate_weight);
    }

    uint64_t left = candidate_rectangle.left;
    uint64_t available_width = candidate_rectangle.width;
    long double consumed_weight = 0.0L;

    for(size_t index = 0u;index < context.candidate_list.size();index++)
    {
        const auto &candidate = context.candidate_list[index];
        long double candidate_weight = (static_cast<long double>(candidate.text.size()) + static_cast<long double>(candidate.comment.size())) + static_cast<long double>(CANDIDATE_LABEL_WEIGHT);
        consumed_weight += max(static_cast<long double>(MINIMUM_CANDIDATE_WEIGHT), candidate_weight);
        long double proportional_width = (static_cast<long double>(available_width) * consumed_weight) / total_weight;
        uint64_t right = candidate_rectangle.left + static_cast<uint64_t>(min(static_cast<long double>(available_width), proportional_width));
        u32string text = (japanese_ime_support::convert_str_to_u32str(to_string(index + size_t{1u})) + U". ") + candidate.text;

        if(!candidate.comment.empty())
        {
            text += U" " + candidate.comment;
        }

        candidate_button_list[index]->set_rect(easyvrui::rectangle_t{left, candidate_rectangle.top, right - left, candidate_rectangle.height});
        candidate_button_list[index]->set_text(text);
        candidate_button_list[index]->set_selected(context.highlight_candidate && (index == context.selected_candidate));
        left = right;
    }

    composing = !context.preedit.empty() || !context.candidate_list.empty();
    update_visibility();
}