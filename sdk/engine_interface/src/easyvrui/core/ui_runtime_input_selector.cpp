#include "ui_runtime.h"
#include "easyvrui/serialization/wire_value.h"
#include "ui_runtime_state.h"
#include "control/button.h"
#include "control/checkbox.h"
#include "control/control.h"
#include "control/control_collection.h"
#include "control/label.h"
#include "control/listbox.h"
#include "control/reference_object.h"
#include "control/text_editor.h"
#include "control/window.h"
#include "engine_configuration.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "common/value.h"
#include "input/input_provider.h"
#include "localization/language_pack.h"
#include "render/render_style.h"
#include "serialization/error_encode.h"
#include "serialization/property_encode.h"
#include "serialization/protocol_key.h"
#include <json.hpp>
#include <algorithm>
#include <cstdint>
#include <exception>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    void ui_runtime::show_input_selector()
    {
        if(auto existing = state->input_selector.surface; existing && !(existing->get_closed() || existing->get_disposed()))
        {
            activate(get_id(*existing));
            refresh_input_selector();
            return;
        }

        if(!is_input_bar_available())
        {
            return;
        }

        static constexpr uint64_t WINDOW_WIDTH = 480u;
        static constexpr uint64_t WINDOW_HEIGHT = 592u;
        static constexpr uint64_t MARGIN = 12u;
        static constexpr uint64_t LABEL_HEIGHT = 36u;
        static constexpr uint64_t LIST_HEIGHT = 192u;
        static constexpr uint64_t CHECKBOX_HEIGHT = 32u;
        static constexpr uint64_t ACTION_WIDTH = 120u;
        static constexpr uint64_t ACTION_HEIGHT = 36u;
        static constexpr uint64_t ACTION_GAP = 12u;
        static constexpr uint64_t ACTION_LEFT = (WINDOW_WIDTH - ((ACTION_WIDTH * 3u) + (ACTION_GAP * 2u))) / 2u;
        static constexpr uint64_t ACTION_TOP = (WINDOW_HEIGHT - MARGIN) - ACTION_HEIGHT;
        static constexpr uint64_t CONTENT_TOP = 0u;
        static constexpr uint64_t CONTENT_WIDTH = WINDOW_WIDTH - (MARGIN * uint64_t{2u});
        static constexpr uint64_t LAYOUT_LIST_TOP = CONTENT_TOP + LABEL_HEIGHT;
        static constexpr uint64_t IME_LABEL_TOP = LAYOUT_LIST_TOP + LIST_HEIGHT;
        static constexpr uint64_t IME_LIST_TOP = IME_LABEL_TOP + LABEL_HEIGHT;
        static constexpr uint64_t LANGUAGE_WIDTH = 144u;
        static constexpr uint64_t IME_LEFT = (MARGIN + LANGUAGE_WIDTH) + MARGIN;
        static constexpr uint64_t IME_WIDTH = (WINDOW_WIDTH - IME_LEFT) - MARGIN;
        auto &language = language_pack::get_current();
        auto owner = get_window_by_id(input_window);
        auto &selector = state->input_selector;
        selector = {};
        selector.control = input_control;
        selector.owner = get_id(*owner);
        selector.restore_input = input_ui_open && input_ui_requested;
        selector.opening = true;
        selector.surface = make_shared<window>(U"input_selector");
        auto surface = selector.surface;
        surface->set_title(language.get_text(U"input_selector_title"));
        surface->set_size(WINDOW_WIDTH, WINDOW_HEIGHT);
        surface->set_movable(false);
        surface->set_resizable(false);
        surface->set_rotatable(false);
        surface->set_scalable(false);
        surface->set_curvature_adjustable(false);
        surface->set_tracking_mode_set({});
        auto layout_label = make_shared<label>(U"input_selector_layout_label");
        layout_label->set_text(language.get_text(U"keyboard_layout_provider"));
        layout_label->set_rect({MARGIN, CONTENT_TOP, CONTENT_WIDTH, LABEL_HEIGHT});
        surface->get_control_list().add(layout_label);
        selector.layout = make_shared<listbox>(U"input_selector_layout");
        selector.layout->set_rect({MARGIN, LAYOUT_LIST_TOP, CONTENT_WIDTH, LIST_HEIGHT});
        surface->get_control_list().add(selector.layout);
        auto language_label = make_shared<label>(U"input_selector_language_label");
        language_label->set_text(language.get_text(U"input_selector_language"));
        language_label->set_rect({MARGIN, IME_LABEL_TOP, LANGUAGE_WIDTH, LABEL_HEIGHT});
        surface->get_control_list().add(language_label);
        selector.language = make_shared<listbox>(U"input_selector_language");
        selector.language->set_rect({MARGIN, IME_LIST_TOP, LANGUAGE_WIDTH, LIST_HEIGHT});
        surface->get_control_list().add(selector.language);
        auto ime_label = make_shared<label>(U"input_selector_ime_label");
        ime_label->set_text(language.get_text(U"keyboard_ime_provider"));
        ime_label->set_rect({IME_LEFT, IME_LABEL_TOP, IME_WIDTH, LABEL_HEIGHT});
        surface->get_control_list().add(ime_label);
        selector.ime = make_shared<listbox>(U"input_selector_ime");
        selector.ime->set_rect({IME_LEFT, IME_LIST_TOP, IME_WIDTH, LIST_HEIGHT});
        surface->get_control_list().add(selector.ime);
        selector.default_ime = make_shared<checkbox>(U"input_selector_default_ime");
        selector.default_ime->set_text(language.get_text(U"input_selector_default_ime"));
        selector.default_ime->set_rect({MARGIN, (IME_LIST_TOP + LIST_HEIGHT) + MARGIN, CONTENT_WIDTH, CHECKBOX_HEIGHT});
        surface->get_control_list().add(selector.default_ime);
        selector.refresh = make_shared<button>(U"input_selector_refresh");
        selector.refresh->set_text(language.get_text(U"input_selector_refresh"));
        selector.refresh->set_rect({ACTION_LEFT, ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
        surface->get_control_list().add(selector.refresh);
        selector.cancel = make_shared<button>(U"input_selector_cancel");
        selector.cancel->set_text(language.get_text(U"input_selector_cancel"));
        selector.cancel->set_rect({(ACTION_LEFT + ACTION_WIDTH) + ACTION_GAP, ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
        surface->get_control_list().add(selector.cancel);
        selector.confirm = make_shared<button>(U"input_selector_confirm");
        selector.confirm->set_text(language.get_text(U"input_selector_confirm"));
        selector.confirm->set_rect({ACTION_LEFT + ((ACTION_WIDTH + ACTION_GAP) * 2u), ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
        surface->get_control_list().add(selector.confirm);
        weak_ptr<uint8_t> token = lifetime;
        weak_ptr<window> target = surface;

        for(auto role : {input_role_t::layout, input_role_t::ime})
        {
            auto list = (role == input_role_t::layout) ? selector.layout : selector.ime;
            weak_ptr<listbox> weak_list = list;

            list->on_selected_index_changed += [this, token, role, weak_list](control_base &, event_args_t &)
            {
                auto list = weak_list.lock();

                if((((token.expired() || !list) || state->input_selector.pending) || state->input_selector.refreshing) || ((state->input_selector.layout != list) && (state->input_selector.ime != list)))
                {
                    return;
                }

                int64_t index = list->get_selected_index();

                for(const auto &provider : state->input_selector.provider_list)
                {
                    if((provider.role != role) || ((role == input_role_t::ime) && (provider.language != state->input_selector.selected_language)))
                    {
                        continue;
                    }

                    if(index == 0)
                    {
                        auto &id = (role == input_role_t::layout) ? state->input_selector.layout_id : state->input_selector.ime_id;
                        id = provider.id;

                        if(role == input_role_t::ime)
                        {
                            if(state->input_selector.checkbox_ime_id != provider.id)
                            {
                                state->input_selector.default_ime->set_checked(provider.default_provider);
                                state->input_selector.checkbox_ime_id = provider.id;
                            }

                            state->input_selector.language_ime_map[provider.language] = provider.id;
                        }

                        return;
                    }

                    index--;
                }
            };
        }

        selector.language->on_selected_index_changed += [this, token, target](control_base &, event_args_t &)
        {
            auto surface = target.lock();

            if((((token.expired() || !surface) || (state->input_selector.surface != surface)) || state->input_selector.pending) || state->input_selector.refreshing)
            {
                return;
            }

            auto &selector = state->input_selector;
            int64_t index = selector.language->get_selected_index();

            if((index < 0) || (static_cast<size_t>(index) >= selector.language_list.size()))
            {
                return;
            }

            selector.selected_language = selector.language_list[static_cast<size_t>(index)];
            auto found = selector.language_ime_map.find(selector.selected_language);
            selector.ime_id = (found == selector.language_ime_map.end()) ? 0u : found->second;
            refresh_input_selector_list();
        };

        selector.refresh->on_click += [this, token, target](control_base &, event_args_t &)
        {
            auto surface = target.lock();

            if((!token.expired() && surface) && (state->input_selector.surface == surface))
            {
                refresh_input_selector();
            }
        };

        selector.confirm->on_click += [this, token, target](control_base &, event_args_t &)
        {
            auto surface = target.lock();

            if((!token.expired() && surface) && (state->input_selector.surface == surface))
            {
                confirm_input_selector();
            }
        };

        selector.cancel->on_click += [this, token, target](control_base &, event_args_t &)
        {
            auto surface = target.lock();

            if(((!token.expired() && surface) && (state->input_selector.surface == surface)) && !state->input_selector.pending)
            {
                close(surface, dialog_result_t::cancel, U"input_selector_cancel", false);
            }
        };

        surface->on_closed += [this, token, target](control_base &, event_args_t &)
        {
            if(!token.expired() && (state->input_selector.surface == target.lock()))
            {
                finish_input_selector();
            }
        };

        surface->on_closing += [this, token, target](control_base &, cancel_event_args_t &event)
        {
            auto surface = target.lock();

            if(((!token.expired() && surface) && (state->input_selector.surface == surface)) && state->input_selector.pending)
            {
                event.cancel = true;
            }
        };

        release_input_bar();

        hide_input_ui([this, token, target](const json &response)
        {
            auto surface = target.lock();

            if(((token.expired() || !surface) || surface->get_closed()) || (state->input_selector.surface != surface))
            {
                return;
            }

            auto &selector = state->input_selector;
            auto input = get_widget(selector.control);
            auto owner = get_window_by_id(selector.owner);

            if(((!response.value(get_response_key(response_key_t::ok), false) || !get_input_capability(input.get()).ime) || !owner) || (((!is_interactable(*input) || (get_owning_window(*input) != owner)) || (state->route_window != selector.owner)) || (state->window_focus_map[selector.owner] != selector.control)))
            {
                input_ui_requested = selector.restore_input && input_ui_open;
                selector = {};
                return;
            }

            if(auto editor = input->get_editor())
            {
                selector.selection_anchor = editor->get_selection_anchor();
                selector.selection_active = editor->get_selection_active();
            }

            selector.opening = false;
            refresh_input_selector();

            if((selector.surface != surface) || (surface->get_closed() || !is_interactable(*owner)))
            {
                return;
            }

            begin_dialog(*surface, owner.get());

            if(((selector.surface != surface) || surface->get_closed()) || (owner->get_closed() || (get_blocking_dialog(*owner) != surface)))
            {
                return;
            }

            clear_reference_pose(*surface);
            surface->reparent(reference_object_t::world, get_world_pose(*surface).has_value());

            if(((selector.surface == surface) && !surface->get_closed()) && selector.layout)
            {
                set_focus(get_id(*selector.layout));
            }
        });
    }

    void ui_runtime::refresh_input_selector_list()
    {
        static constexpr char32_t ACTIVE_PREFIX[] = U"[*] ";
        static constexpr char32_t INACTIVE_PREFIX[] = U"    ";
        static constexpr char32_t STATE_PREFIX[] = U" (";
        static constexpr char32_t STATE_SUFFIX[] = U")";
        static constexpr char32_t ERROR_SEPARATOR[] = U" - ";
        static constexpr char32_t LANGUAGE_KEY_INPUT_PROVIDER_STARTING[] = U"input_provider_starting";
        static constexpr char32_t LANGUAGE_KEY_INPUT_SELECTOR_START_AND_SWITCH[] = U"input_selector_start_and_switch";
        static constexpr char32_t LANGUAGE_KEY_INPUT_SELECTOR_UNAVAILABLE[] = U"input_selector_unavailable";
        static constexpr char32_t LANGUAGE_KEY_INPUT_SELECTOR_PROVIDER_ERROR[] = U"input_selector_provider_error";
        auto &language = language_pack::get_current();
        auto &selector = state->input_selector;

        if(((!selector.surface || selector.surface->get_closed()) || selector.pending) || selector.refreshing)
        {
            return;
        }

        selector.refreshing = true;

        try
        {
            selector.language_list.clear();
            unordered_set<u32string> language_set;
            u32string active_language;

            for(const auto &provider : selector.provider_list)
            {
                if(provider.role != input_role_t::ime)
                {
                    continue;
                }

                if(language_set.insert(provider.language).second)
                {
                    selector.language_list.push_back(provider.language);
                }

                if(provider.active)
                {
                    active_language = provider.language;
                }
            }

            if(find(selector.language_list.begin(), selector.language_list.end(), selector.selected_language) == selector.language_list.end())
            {
                selector.selected_language = active_language;

                if(selector.selected_language.empty() && !selector.language_list.empty())
                {
                    selector.selected_language = selector.language_list.front();
                }

                auto found = selector.language_ime_map.find(selector.selected_language);
                selector.ime_id = (found == selector.language_ime_map.end()) ? 0u : found->second;
            }

            vector<u32string> language_text_list;
            int64_t language_index = NO_ITEM_INDEX;

            for(const auto &code : selector.language_list)
            {
                if(code == selector.selected_language)
                {
                    language_index = static_cast<int64_t>(language_text_list.size());
                }

                language_text_list.push_back(get_input_language_name(code));
            }

            if(selector.language->get_item_list().get_item_list() != language_text_list)
            {
                uint64_t scroll_offset = selector.language->get_scroll_offset();
                selector.language->get_item_list().assign(language_text_list);
                selector.language->set_scroll_offset(scroll_offset);
            }

            selector.language->set_selected_index(language_index);
            selector.language->set_enabled(!language_text_list.empty());

            for(auto role : {input_role_t::layout, input_role_t::ime})
            {
                auto list = (role == input_role_t::layout) ? selector.layout : selector.ime;
                vector<u32string> text_list;
                int64_t active_index = NO_ITEM_INDEX;
                auto &selected_id = (role == input_role_t::layout) ? selector.layout_id : selector.ime_id;

                auto selected = find_if(selector.provider_list.begin(), selector.provider_list.end(), [&](const provider_info_t &provider)
                {
                    return ((provider.id == selected_id) && (provider.role == role)) && ((role == input_role_t::layout) || (provider.language == selector.selected_language));
                });

                if(selected == selector.provider_list.end())
                {
                    selected_id = 0u;
                    auto fallback = selector.provider_list.end();

                    for(auto provider = selector.provider_list.begin();provider != selector.provider_list.end();provider++)
                    {
                        if((provider->role != role) || ((role == input_role_t::ime) && (provider->language != selector.selected_language)))
                        {
                            continue;
                        }

                        bool available = provider->configured || (provider->state == input_provider_state_t::running);

                        if((fallback == selector.provider_list.end()) || (available && (!fallback->configured && (fallback->state != input_provider_state_t::running))))
                        {
                            fallback = provider;
                        }

                        if(provider->active)
                        {
                            fallback = provider;
                            break;
                        }
                    }

                    if(fallback != selector.provider_list.end())
                    {
                        selected_id = fallback->id;
                    }
                }

                for(const auto &provider : selector.provider_list)
                {
                    if((provider.role != role) || ((role == input_role_t::ime) && (provider.language != selector.selected_language)))
                    {
                        continue;
                    }

                    u32string text = provider.active ? ACTIVE_PREFIX : INACTIVE_PREFIX;
                    text += provider.name.empty() ? convert_str_to_u32str(to_string(provider.id)) : provider.name;

                    if(provider.id == selected_id)
                    {
                        active_index = static_cast<int64_t>(text_list.size());
                    }

                    if(provider.state == input_provider_state_t::starting)
                    {
                        text += (u32string(STATE_PREFIX) + language.get_text(LANGUAGE_KEY_INPUT_PROVIDER_STARTING)) + STATE_SUFFIX;
                    }
                    else if(provider.state == input_provider_state_t::stopped)
                    {
                        text += (u32string(STATE_PREFIX) + language.get_text(provider.configured ? LANGUAGE_KEY_INPUT_SELECTOR_START_AND_SWITCH : LANGUAGE_KEY_INPUT_SELECTOR_UNAVAILABLE)) + STATE_SUFFIX;
                    }

                    if(!provider.error.empty())
                    {
                        text += u32string(ERROR_SEPARATOR) + language.get_text(LANGUAGE_KEY_INPUT_SELECTOR_PROVIDER_ERROR);
                    }

                    text_list.push_back(move(text));
                }

                if(list->get_item_list().get_item_list() != text_list)
                {
                    uint64_t scroll_offset = list->get_scroll_offset();
                    list->get_item_list().assign(text_list);
                    list->set_scroll_offset(scroll_offset);
                }

                list->set_selected_index(active_index);
                list->set_enabled(!text_list.empty());
            }

            if(selector.ime_id != 0u)
            {
                selector.language_ime_map[selector.selected_language] = selector.ime_id;
            }

            auto selected_ime = find_if(selector.provider_list.begin(), selector.provider_list.end(), [&](const provider_info_t &provider)
            {
                return (provider.role == input_role_t::ime) && (provider.id == selector.ime_id);
            });

            if(selector.checkbox_ime_id != selector.ime_id)
            {
                selector.default_ime->set_checked((selected_ime != selector.provider_list.end()) && selected_ime->default_provider);
                selector.checkbox_ime_id = selector.ime_id;
            }

            selector.default_ime->set_enabled(selected_ime != selector.provider_list.end());
            selector.refreshing = false;
        }
        catch(...)
        {
            selector.refreshing = false;
            throw;
        }
    }

    void ui_runtime::refresh_input_selector()
    {
        auto &selector = state->input_selector;

        if((!selector.surface || selector.surface->get_closed()) || selector.pending)
        {
            return;
        }

        try
        {
            auto surface = selector.surface;
            selector.provider_revision++;
            uint64_t revision = selector.provider_revision;
            weak_ptr<uint8_t> token = lifetime;

            state->service.send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_list)}}, [this, token, surface, revision](const json &response)
            {
                if(((token.expired() || surface->get_closed()) || (state->input_selector.surface != surface)) || ((state->input_selector.provider_revision != revision) || state->input_selector.pending))
                {
                    return;
                }

                if(response.value(get_response_key(response_key_t::ok), false))
                {
                    state->input_selector.provider_list = decode_input_provider_list(response.at(get_response_key(response_key_t::value)));
                    refresh_input_selector_list();
                }
                else
                {
                    show_input_selector_error(get_input_selector_error(response.value(get_response_key(response_key_t::error), json::object())));
                }
            });
        }
        catch(const exception &error)
        {
            if((selector.surface) && !selector.surface->get_closed())
            {
                show_input_selector_error(get_input_selector_error(encode_error_payload(error)));
            }
        }
    }

    void ui_runtime::show_input_selector_error(const u32string &message)
    {
        auto &selector = state->input_selector;

        if(!selector.surface || selector.surface->get_closed())
        {
            return;
        }

        if(!selector.error)
        {
            static constexpr uint64_t ERROR_MARGIN = 12u;
            static constexpr uint64_t ERROR_HEIGHT = 32u;
            static constexpr uint64_t ACTION_HEIGHT = 36u;
            const auto &rectangle = selector.surface->get_rect();
            selector.error = make_shared<label>(U"input_selector_error");
            selector.error->set_rect({ERROR_MARGIN, ((rectangle.height - (ERROR_MARGIN * uint64_t{2u})) - ACTION_HEIGHT) - ERROR_HEIGHT, rectangle.width - (ERROR_MARGIN * uint64_t{2u}), ERROR_HEIGHT});
            selector.surface->get_control_list().add(selector.error);
        }

        selector.error->set_text(message);
    }

    u32string ui_runtime::get_input_selector_error(const json &error) const
    {
        static constexpr char32_t LANGUAGE_KEY_INPUT_PROVIDER_SELECT_FAILED[] = U"input_provider_select_failed";
        auto &language = language_pack::get_current();

        if(!error.is_object())
        {
            return language.get_text(LANGUAGE_KEY_INPUT_PROVIDER_SELECT_FAILED);
        }

        auto key = error.find(get_common_key(common_key_t::language_key));

        if((key == error.end()) || !key->is_string())
        {
            return language.get_text(LANGUAGE_KEY_INPUT_PROVIDER_SELECT_FAILED);
        }

        const auto &language_key = key->get_ref<const string &>();

        if(language_key == "input_provider_start_failed")
        {
            auto argument = error.find(get_common_key(common_key_t::argument_list));

            if(((argument != error.end()) && (argument->is_array() && (argument->size() == 1u))) && argument->front().is_string())
            {
                const auto &id = argument->front().get_ref<const string &>();
                static constexpr size_t MAXIMUM_ID_LENGTH = static_cast<size_t>(numeric_limits<uint64_t>::digits10) + size_t{1u};

                if((!id.empty() && (id.size() <= MAXIMUM_ID_LENGTH)) && (id.find_first_not_of("0123456789") == string::npos))
                {
                    return convert_str_to_u32str(language.get_message(language_key, {id}));
                }
            }
        }

        return (language.get_text(LANGUAGE_KEY_INPUT_PROVIDER_SELECT_FAILED) + U"\n") + get_user_error_message(language_key);
    }

    void ui_runtime::confirm_input_selector()
    {
        auto &selector = state->input_selector;

        if((!selector.surface || selector.surface->get_closed()) || (selector.pending || selector.opening))
        {
            return;
        }

        auto surface = selector.surface;
        weak_ptr<uint8_t> token = lifetime;
        set_input_selector_pending(true);

        try
        {
            state->service.send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_list)}}, [this, token, surface](const json &response)
            {
                if((token.expired() || surface->get_closed()) || (state->input_selector.surface != surface))
                {
                    return;
                }

                set_input_selector_pending(false);

                if(response.value(get_response_key(response_key_t::ok), false))
                {
                    confirm_input_selector_list(decode_input_provider_list(response.at(get_response_key(response_key_t::value))));
                }
                else
                {
                    show_input_selector_error(get_input_selector_error(response.value(get_response_key(response_key_t::error), json::object())));
                }
            });
        }
        catch(const exception &error)
        {
            if((selector.surface == surface) && !surface->get_closed())
            {
                set_input_selector_pending(false);
                show_input_selector_error(get_input_selector_error(encode_error_payload(error)));
            }
        }
    }

    void ui_runtime::set_input_selector_pending(bool value)
    {
        auto &selector = state->input_selector;
        selector.pending = value;
        selector.layout->set_enabled(!value && !selector.layout->get_item_list().is_empty());
        selector.language->set_enabled(!value && !selector.language->get_item_list().is_empty());
        selector.ime->set_enabled(!value && !selector.ime->get_item_list().is_empty());
        selector.default_ime->set_enabled(!value && (selector.ime_id != 0u));
        selector.confirm->set_enabled(!value);
        selector.cancel->set_enabled(!value);
        selector.refresh->set_enabled(!value);
    }

    void ui_runtime::confirm_input_selector_list(const vector<provider_info_t> &current_provider_list)
    {
        auto &selector = state->input_selector;

        if((!selector.surface || selector.surface->get_closed()) || selector.pending)
        {
            return;
        }

        selector.selection_list.clear();
        selector.selection_index = 0u;

        for(auto role : {input_role_t::layout, input_role_t::ime})
        {
            auto list = (role == input_role_t::layout) ? selector.layout : selector.ime;
            int64_t index = list->get_selected_index();
            auto found = selector.provider_list.end();

            for(auto provider = selector.provider_list.begin();provider != selector.provider_list.end();provider++)
            {
                if((provider->role != role) || ((role == input_role_t::ime) && (provider->language != selector.selected_language)))
                {
                    continue;
                }

                if(index == 0)
                {
                    found = provider;
                    break;
                }

                index--;
            }

            if(found == selector.provider_list.end())
            {
                if(!list->get_item_list().is_empty())
                {
                    return;
                }

                continue;
            }

            auto current = find_if(current_provider_list.begin(), current_provider_list.end(), [id = found->id](const provider_info_t &provider)
            {
                return provider.id == id;
            });

            if(current == current_provider_list.end())
            {
                show_input_selector_error(language_pack::get_current().get_text(U"input_selector_unavailable"));
                return;
            }

            bool use_default = (role == input_role_t::ime) && selector.default_ime->get_checked();

            if(!current->active || use_default)
            {
                if(!current->configured && (current->state != input_provider_state_t::running))
                {
                    show_input_selector_error(language_pack::get_current().get_text(U"input_selector_unavailable"));
                    return;
                }

                selector.selection_list.push_back(found->id);
            }
        }

        selector.default_provider_id = selector.default_ime->get_checked() ? selector.ime_id : uint64_t{0u};
        selector.pending = true;
        selector.default_ime->set_enabled(false);
        selector.layout->set_enabled(false);
        selector.language->set_enabled(false);
        selector.ime->set_enabled(false);
        selector.confirm->set_enabled(false);
        selector.cancel->set_enabled(false);
        selector.refresh->set_enabled(false);
        select_input_provider();
    }

    void ui_runtime::select_input_provider()
    {
        auto &selector = state->input_selector;

        if(selector.selection_index == selector.selection_list.size())
        {
            selector.pending = false;
            close(selector.surface, dialog_result_t::ok, U"input_selector_confirm", true);
            return;
        }

        uint64_t id = selector.selection_list[selector.selection_index];
        weak_ptr<uint8_t> token = lifetime;
        weak_ptr<window> target = selector.surface;

        try
        {
            engine_configuration::get_current().select_input_provider(id, [this, token, target](const json &response)
            {
                auto surface = target.lock();

                if(((token.expired() || !surface) || surface->get_closed()) || (state->input_selector.surface != surface))
                {
                    return;
                }

                auto &selector = state->input_selector;
                bool success = response.value(get_response_key(response_key_t::ok), false) && (response.value(get_response_key(response_key_t::value), json(nullptr)) == true);

                if(success)
                {
                    selector.selection_index++;
                    select_input_provider();
                    return;
                }

                selector.pending = false;
                selector.confirm->set_enabled(true);
                selector.cancel->set_enabled(true);
                selector.refresh->set_enabled(true);
                selector.default_ime->set_enabled(selector.ime_id != 0u);
                refresh_input_selector();
                show_input_selector_error(get_input_selector_error(response.value(get_response_key(response_key_t::error), json::object())));
            },
            id == selector.default_provider_id);
        }
        catch(const exception &error)
        {
            selector.pending = false;
            selector.confirm->set_enabled(true);
            selector.cancel->set_enabled(true);
            selector.refresh->set_enabled(true);
            selector.default_ime->set_enabled(selector.ime_id != 0u);
            refresh_input_selector();
            show_input_selector_error(get_input_selector_error(encode_error_payload(error)));
        }
    }

    void ui_runtime::finish_input_selector()
    {
        auto selector = move(state->input_selector);
        state->input_selector = {};
        auto input = get_widget(selector.control);
        auto owner = get_window_by_id(selector.owner);

        if(((((stopped || component_session) || component_registration_pending) || !input) || !owner) || ((!input->is_focusable() || !is_interactable(*input)) || (get_owning_window(*input) != owner)))
        {
            return;
        }

        if(auto editor = input->get_editor(); editor && get_input_capability(input.get()).ime)
        {
            editor->set_selection(selector.selection_anchor, selector.selection_active);
        }

        activate(selector.owner);
        set_focus(selector.control);
        input_ui_requested = selector.restore_input && can_open_input_ui(input.get());
        sync_input_ui();
    }

    void ui_runtime::sync_input_selector()
    {
        auto &selector = state->input_selector;

        if(!selector.surface)
        {
            return;
        }

        auto surface = selector.surface;
        auto owner = get_window_by_id(selector.owner);
        auto input = get_widget(selector.control);

        if(((!owner || surface->get_closed()) || !get_input_capability(input.get()).ime) || ((component_session || component_registration_pending) || ((!owner->get_visible() || !owner->get_enabled()) || (owner->get_closed() || owner->get_disposed()))))
        {
            if(!surface->get_closed())
            {
                close(surface, dialog_result_t::cancel, U"input_selector_invalid", true);
            }

            if(state->input_selector.surface == surface)
            {
                state->input_selector = {};
            }
        }
    }
}