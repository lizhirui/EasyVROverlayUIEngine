#include "ui_runtime.h"
#include "easyvrui/serialization/wire_value.h"
#include "ui_runtime_state.h"
#include "common/value.h"
#include "control/button.h"
#include "control/control_collection.h"
#include "control/label.h"
#include "control/text_editor.h"
#include "control/window.h"
#include "input/input_provider.h"
#include "localization/language_pack.h"
#include "render/render_style.h"
#include "serialization/property_encode.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    u32string ui_runtime::get_input_language_name(const u32string &code)
    {
        auto &language = language_pack::get_current();

        if(code == U"zh")
        {
            return language.get_text(U"input_language_zh");
        }

        if(code == U"en")
        {
            return language.get_text(U"input_language_en");
        }

        if(code == U"ja")
        {
            return language.get_text(U"input_language_ja");
        }

        return code;
    }

    bool ui_runtime::is_input_bar_available() const
    {
        if((((stopped || component_session) || component_registration_pending) || !state->service.get_connected()) || state->input_selector.surface)
        {
            return false;
        }

        if(((!input_ui_open || !input_ui_requested) || input_hide_pending) || ((input_window == 0u) || (state->route_window != input_window)))
        {
            return false;
        }

        auto owner = get_window_by_id(input_window);

        if(((!owner || owner->get_auxiliary()) || owner->get_disposed()) || !is_interactable(*owner))
        {
            return false;
        }

        if((owner->get_rect().width == 0u) || !state->input_rectangle.is_object())
        {
            return false;
        }

        auto input = get_widget(input_control);

        if((!input || (get_owning_window(*input) != owner)) || !is_interactable(*input))
        {
            return false;
        }

        auto editor = input->get_editor();

        if(!editor || editor->get_read_only())
        {
            return false;
        }

        return true;
    }

    void ui_runtime::release_input_bar(bool clear_provider_list)
    {
        auto surface = move(state->input_bar.surface);
        state->input_bar.language.reset();
        state->input_bar.ime.reset();
        state->input_bar.select.reset();
        state->input_bar.owner = 0u;
        state->input_bar.control = 0u;

        if(clear_provider_list)
        {
            state->input_bar.provider_list.clear();
        }

        if(surface && (!surface->get_closed() && !surface->get_disposed()))
        {
            close(surface, dialog_result_t::cancel, U"input_bar_inactive", true);
        }
    }

    void ui_runtime::sync_input_bar()
    {
        if(!is_input_bar_available())
        {
            release_input_bar();
            return;
        }

        auto owner = get_window_by_id(input_window);
        auto &bar = state->input_bar;

        if((bar.surface && (bar.surface->get_closed() || bar.surface->get_disposed())) || ((bar.owner != input_window) || (bar.control != input_control)))
        {
            release_input_bar();
        }

        if(!bar.surface)
        {
            bar.owner = input_window;
            bar.control = input_control;
            bar.surface = make_shared<window>(U"input_bar");
            bar.surface->set_auxiliary(true);
            bar.surface->set_show_title_bar(false);
            bar.surface->set_show_close_button(false);
            bar.surface->set_tracking_mode_set({});
            bar.surface->set_movable(false);
            bar.surface->set_resizable(false);
            bar.surface->set_rotatable(false);
            bar.surface->set_scalable(false);
            bar.surface->set_curvature_adjustable(false);
            bar.language = make_shared<label>(U"label_language");
            auto font = bar.language->get_font();
            font.size = render_style::INPUT_BAR_FONT_SIZE;
            bar.language->set_font(font);
            bar.surface->get_control_list().add(bar.language);
            bar.ime = make_shared<label>(U"label_ime");
            bar.ime->set_font(font);
            bar.surface->get_control_list().add(bar.ime);
            bar.select = make_shared<button>(U"button_input_selector");
            bar.select->set_font(font);
            weak_ptr<uint8_t> token = lifetime;
            weak_ptr<window> target = bar.surface;

            bar.select->on_click += [this, token, target](control_base &, event_args_t &)
            {
                auto surface = target.lock();

                if((!token.expired() && surface) && (state->input_bar.surface == surface))
                {
                    show_input_selector();
                }
            };

            bar.surface->get_control_list().add(bar.select);
        }

        u32string language_text;
        u32string ime_text;

        for(const auto &provider : bar.provider_list)
        {
            if((provider.role == input_role_t::ime) && provider.active)
            {
                language_text = get_input_language_name(provider.language);
                ime_text = provider.name;
                break;
            }
        }

        auto &language = language_pack::get_current();
        auto switch_text = language.get_text(U"input_selector_button");
        bool layout_changed = ((!bar.surface->get_loaded() || (bar.language->get_text() != language_text)) || (bar.ime->get_text() != ime_text)) || (bar.select->get_text() != switch_text);

        if(layout_changed)
        {
            bar.language->set_text(language_text);
            bar.ime->set_text(ime_text);
            bar.select->set_text(switch_text);
            const auto &font = bar.language->get_font();

            auto measure_width = [this, &font](const u32string &text)
            {
                double width = measure ? measure(text, font) : (static_cast<double>(text.size()) * static_cast<double>(font.size));
                return static_cast<uint64_t>(ceil(max(0.0, width)));
            };

            uint64_t language_width = max(uint64_t{1u}, measure_width(language_text));
            uint64_t ime_width = measure_width(ime_text);
            uint64_t button_width = max(render_style::INPUT_BAR_SWITCH_MINIMUM_WIDTH, measure_width(switch_text) + (render_style::INPUT_BAR_PADDING * uint64_t{2u}));
            uint64_t padding_width = (render_style::INPUT_BAR_PADDING + render_style::INPUT_BAR_COLUMN_GAP) * uint64_t{2u};
            uint64_t width = max(render_style::INPUT_BAR_MINIMUM_WIDTH, ((language_width + ime_width) + button_width) + padding_width);
            uint64_t height = render_style::INPUT_BAR_HEIGHT - (render_style::INPUT_BAR_PADDING * uint64_t{2u});
            uint64_t ime_left = (render_style::INPUT_BAR_PADDING + language_width) + render_style::INPUT_BAR_COLUMN_GAP;
            uint64_t button_left = (width - render_style::INPUT_BAR_PADDING) - button_width;
            ime_width = (button_left - ime_left) - render_style::INPUT_BAR_COLUMN_GAP;
            bar.language->set_rect({render_style::INPUT_BAR_PADDING, render_style::INPUT_BAR_PADDING, language_width, height});
            bar.ime->set_rect({ime_left, render_style::INPUT_BAR_PADDING, ime_width, height});
            bar.select->set_rect({button_left, render_style::INPUT_BAR_PADDING, button_width, height});
            bar.surface->set_size(width, render_style::INPUT_BAR_HEIGHT);
        }

        double physical_scale = owner->get_physical_scale();

        if(bar.surface->get_physical_scale() != physical_scale)
        {
            bar.surface->set_physical_scale(physical_scale);
        }

        if(!bar.surface->get_visible())
        {
            bar.surface->show();
        }
    }

    void ui_runtime::update_input_bar_provider_list(const json &provider_list)
    {
        auto value = decode_input_provider_list(provider_list);

        if(value == state->input_bar.provider_list)
        {
            return;
        }

        state->input_bar.provider_list = move(value);

        if(state->input_selector.surface)
        {
            state->input_selector.provider_list = state->input_bar.provider_list;
            refresh_input_selector_list();
        }

        sync_input_bar();
    }
}