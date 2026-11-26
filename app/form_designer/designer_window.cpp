#include "designer_window.h"
#include "design_property_map.h"
#include "application_support.h"
#include "designer_document_page_ui.h"
#include "designer_control_registry.h"
#include "designer_configuration.h"
#include "designer_error.h"
#include "designer_language.h"
#include "designer_menu_dialog.h"
#include "designer_table_dialog.h"
#include "designer_table_dialog_ui.h"
#include "designer_dialog_layout.h"
#include "designer_tree_dialog.h"
#include "designer_toolbar_dialog.h"
#include "designer_toolbox_button.h"
#include "designer_toolbox_icon.h"
#include "designer_render_context.h"
#include "document/design_serialization.h"
#include "driver/design_file.h"
#include "driver/design_file_monitor.h"
#include "export/design_exporter.h"
#include "propertygrid.h"
#include <easyvrui.h>
#include <json.hpp>
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

using namespace std;
using namespace easyvrui;

class designer_window::implementation
{
    private:
        class document_page : public tabpage
        {
            private:
                shared_ptr<designer_document_page_ui> design_layout;
                shared_ptr<design_surface> surface;

            public:
                document_page(const u32string &name, const shared_ptr<design_document> &document, const shared_ptr<designer_control_registry> &registry) : tabpage(name)
                {
                    design_layout = make_shared<designer_document_page_ui>(U"__document_layout");
                    auto viewport = design_layout->get_control_list().remove(*design_layout->scrollpanel_design);
                    auto &slot = *design_layout->blank_design_surface;
                    size_t index = design_layout->scrollpanel_design->get_control_list().get_index(slot);
                    surface = make_shared<design_surface>(U"control_design_surface_document");
                    surface->set_rect(slot.get_rect());
                    auto placeholder = design_layout->scrollpanel_design->get_control_list().remove(slot);
                    placeholder->dispose();
                    design_layout->scrollpanel_design->get_control_list().insert(index, surface);
                    get_control_list().add(viewport);
                    design_layout->dispose();
                    surface->set_document(document, registry);
                }

                virtual const shared_ptr<scrollpanel> &get_viewport() const
                {
                    return design_layout->scrollpanel_design;
                }

                virtual const shared_ptr<design_surface> &get_surface() const
                {
                    return surface;
                }
        };

        struct document_view_t
        {
            shared_ptr<design_document> document;
            shared_ptr<document_page> page;
            unordered_map<uint64_t, bool> outline_expansion_map;
            shared_ptr<window> preview;
            uint64_t preview_close_subscription = 0u;
            unordered_map<uint64_t, weak_ptr<control>> runtime_control_map;
            unordered_map<uint64_t, vector<designer_property_t>> runtime_snapshot;
            bool runtime_locked = false;
            optional<design_file_fingerprint_t> observed_file;
            shared_ptr<design_file_snapshot_t> pending_file;
            function<void()> ready_save;
            bool close_after_save = false;
            uint64_t file_revision = 0u;
            bool save_pending = false;
        };

        class refresh_guard
        {
            private:
                bool &flag;

            public:
                explicit refresh_guard(bool &value) : flag(value)
                {
                    flag = true;
                }

                ~refresh_guard()
                {
                    flag = false;
                }
        };

        class outline_tree : public treeview
        {
            private:
                function<void(tree_node *, bool)> select_handler;
                bool pointer_selection = false;
                bool extend_selection = false;

            protected:
                void process_input(control_input_event_args_t &event) override
                {
                    if(event.type == control_input_type_t::pointer_down)
                    {
                        extend_selection = event.ctrl || event.shift;
                    }

                    if(event.type == control_input_type_t::click)
                    {
                        refresh_guard guard(pointer_selection);
                        treeview::process_input(event);
                    }
                    else
                    {
                        treeview::process_input(event);
                    }
                }

            public:
                outline_tree(const u32string &name, function<void(tree_node *, bool)> select) : treeview(name), select_handler(move(select))
                {
                }

                bool get_pointer_selection() const
                {
                    return pointer_selection;
                }

                void set_selected_node(tree_node *value) override
                {
                    treeview::set_selected_node(value);

                    if(pointer_selection)
                    {
                        select_handler(value, extend_selection);
                    }
                }
        };

        class rich_text_dialog : public designer_table_dialog_ui
        {
            private:
                static constexpr array<const char32_t *, 4u> FLAG_NAME_LIST{U"bold", U"italic", U"underline", U"strikethrough"};
                static constexpr array<optional<bool> rich_text_font_t::*, 4u> FLAG_MEMBER_LIST{&rich_text_font_t::bold, &rich_text_font_t::italic, &rich_text_font_t::underline, &rich_text_font_t::strikethrough};
                designer_language language;
                vector<rich_text_t> run_list;
                uint32_t foreground;
                int64_t selected = -1;
                bool syncing = false;
                shared_ptr<listbox> listbox_run;
                shared_ptr<textbox> textbox_run;
                shared_ptr<textbox> textbox_family;
                shared_ptr<textbox> textbox_size;
                shared_ptr<button> button_foreground;
                shared_ptr<button> button_background;
                shared_ptr<button> button_inherit_foreground;
                shared_ptr<button> button_inherit_background;
                array<shared_ptr<combobox>, FLAG_NAME_LIST.size()> flag_list;

                template <typename control_type>
                shared_ptr<control_type> add_control(const u32string &name, const rectangle_t &rectangle)
                {
                    auto item = make_shared<control_type>(name);
                    item->set_rect(rectangle);
                    get_control_list().add(item);
                    return item;
                }

                void add_label(const u32string &name, const u32string &key, const rectangle_t &rectangle)
                {
                    add_control<label>(name, rectangle)->set_text(language.get_text(key));
                }

                bool commit_editor()
                {
                    if(selected < 0)
                    {
                        return true;
                    }

                    auto &run = run_list[static_cast<size_t>(selected)];
                    const auto &family = textbox_family->get_text();
                    auto raw_size = form_designer_support::convert_u32str_to_str(textbox_size->get_text());
                    uint64_t size = 0u;
                    auto parsed = from_chars(raw_size.data(), raw_size.data() + raw_size.size(), size);

                    if(!raw_size.empty() && (((parsed.ec != errc{}) || (parsed.ptr != (raw_size.data() + raw_size.size()))) || (size == 0u)))
                    {
                        show_messagebox(language.get_text(U"rich_text_size_invalid"), language.get_text(U"error"), messagebox_icon_t::error, *this);
                        return false;
                    }

                    if(family.find(U'\0') != u32string::npos)
                    {
                        show_messagebox(language.get_text(U"designer_font_value"), language.get_text(U"error"), messagebox_icon_t::error, *this);
                        return false;
                    }

                    run.text = textbox_run->get_text();
                    run.font.family = family.empty() ? optional<u32string>{} : optional<u32string>{family};
                    run.font.size = raw_size.empty() ? optional<uint64_t>{} : optional<uint64_t>{size};

                    for(size_t index = 0u;index < flag_list.size();index++)
                    {
                        int64_t flag = flag_list[index]->get_selected_index();
                        (run.font.*FLAG_MEMBER_LIST[index]) = (flag <= 0) ? optional<bool>{} : optional<bool>{flag == 1};
                    }

                    return true;
                }

                void refresh_color()
                {
                    auto foreground_text = language.get_text(U"rich_text_foreground");
                    auto background_text = language.get_text(U"rich_text_background");

                    if(selected >= 0)
                    {
                        const auto &run = run_list[static_cast<size_t>(selected)];

                        if(run.foreground_color)
                        {
                            foreground_text += form_designer_support::convert_str_to_u32str(format(" #{:08x}", *run.foreground_color));
                        }

                        if(run.background_color)
                        {
                            background_text += form_designer_support::convert_str_to_u32str(format(" #{:08x}", *run.background_color));
                        }
                    }

                    button_foreground->set_text(foreground_text);
                    button_background->set_text(background_text);
                }

                void refresh_field()
                {
                    const rich_text_t EMPTY;
                    bool has_run = selected >= 0;
                    const auto &run = has_run ? run_list[static_cast<size_t>(selected)] : EMPTY;
                    textbox_run->set_text(run.text);
                    textbox_family->set_text(run.font.family.value_or(u32string{}));
                    textbox_size->set_text(run.font.size ? form_designer_support::convert_str_to_u32str(to_string(*run.font.size)) : u32string{});

                    for(const auto &item : {textbox_run, textbox_family, textbox_size})
                    {
                        item->set_enabled(has_run);
                    }

                    for(size_t index = 0u;index < flag_list.size();index++)
                    {
                        auto value = run.font.*FLAG_MEMBER_LIST[index];
                        flag_list[index]->set_selected_index(value ? ((*value) ? 1 : 2) : 0);
                        flag_list[index]->set_enabled(has_run);
                    }

                    for(const auto &item : {button_foreground, button_background, button_inherit_foreground, button_inherit_background})
                    {
                        item->set_enabled(has_run);
                    }

                    button_remove->set_enabled(has_run);
                    button_up->set_enabled(selected > 0);
                    button_down->set_enabled(has_run && ((static_cast<size_t>(selected) + 1u) < run_list.size()));
                    refresh_color();
                }

                void refresh_list(int64_t index)
                {
                    refresh_guard guard(syncing);
                    vector<u32string> caption_list;
                    caption_list.reserve(run_list.size());

                    for(const auto &run : run_list)
                    {
                        size_t count = min(size_t{30u}, run.text.find_first_of(U"\r\n"));
                        caption_list.push_back(run.text.empty() ? language.get_text(U"rich_text_empty") : run.text.substr(0u, count));
                    }

                    listbox_run->get_item_list().assign(move(caption_list));
                    selected = index;
                    listbox_run->set_selected_index(index);
                    refresh_field();
                }

                void choose_color(bool is_background, bool inherit)
                {
                    if((selected < 0) || !commit_editor())
                    {
                        return;
                    }

                    auto &run = run_list[static_cast<size_t>(selected)];
                    auto &color = is_background ? run.background_color : run.foreground_color;

                    if(inherit)
                    {
                        color.reset();
                    }
                    else
                    {
                        uint32_t base = is_background ? 0u : foreground;
                        auto choice = color_dialog(color.value_or(base), language.get_text(is_background ? U"rich_text_background" : U"rich_text_foreground"), base, this);

                        if(choice)
                        {
                            color = *choice;
                        }
                    }

                    refresh_color();
                }

                void dispatch(const u32string &action)
                {
                    if(action == U"cancel")
                    {
                        set_dialog_result(dialog_result_t::cancel);
                        return;
                    }

                    if(!commit_editor())
                    {
                        return;
                    }

                    if(action == U"confirm")
                    {
                        set_dialog_result(dialog_result_t::ok);
                    }
                    else if(action == U"add")
                    {
                        run_list.push_back(rich_text_t{});
                        refresh_list(static_cast<int64_t>(run_list.size() - 1u));
                    }
                    else if(selected >= 0)
                    {
                        if(action == U"remove")
                        {
                            run_list.erase(run_list.begin() + static_cast<ptrdiff_t>(selected));
                            refresh_list(run_list.empty() ? int64_t{-1} : min(selected, static_cast<int64_t>(run_list.size() - 1u)));
                        }
                        else
                        {
                            int64_t target = selected + ((action == U"up") ? -1 : 1);

                            if((target >= 0) && (static_cast<size_t>(target) < run_list.size()))
                            {
                                swap(run_list[static_cast<size_t>(selected)], run_list[static_cast<size_t>(target)]);
                                refresh_list(target);
                            }
                        }
                    }
                }

            public:
                rich_text_dialog(vector<rich_text_t> value, uint32_t default_color) : designer_table_dialog_ui(U"designer_rich_text_dialog"), run_list(move(value)), foreground(default_color)
                {
                    set_title(language.get_text(U"edit_rich_text_list"));
                    auto unused = get_control_list().remove(*blank_grid_content);
                    unused->dispose();
                    listbox_run = add_control<listbox>(U"listbox_rich_run", {16u, 20u, 320u, 464u});
                    add_label(U"label_rich_text", U"property_text", {360u, 20u, 624u, 32u});
                    textbox_run = add_control<textbox>(U"textbox_rich_text", {360u, 60u, 624u, 106u});
                    textbox_run->set_multiline(true);
                    button_foreground = add_control<button>(U"button_rich_foreground", {360u, 182u, 304u, 38u});
                    button_background = add_control<button>(U"button_rich_background", {360u, 230u, 304u, 38u});
                    button_inherit_foreground = add_control<button>(U"button_inherit_rich_foreground", {680u, 182u, 304u, 38u});
                    button_inherit_background = add_control<button>(U"button_inherit_rich_background", {680u, 230u, 304u, 38u});
                    button_inherit_foreground->set_text(language.get_text(U"rich_text_inherit"));
                    button_inherit_background->set_text(language.get_text(U"rich_text_transparent"));
                    add_label(U"label_rich_family", U"rich_text_family", {360u, 278u, 176u, 38u});
                    textbox_family = add_control<textbox>(U"textbox_rich_family", {536u, 278u, 448u, 38u});
                    add_label(U"label_rich_size", U"rich_text_size", {360u, 326u, 176u, 38u});
                    textbox_size = add_control<textbox>(U"textbox_rich_size", {536u, 326u, 448u, 38u});

                    for(size_t index = 0u;index < flag_list.size();index++)
                    {
                        uint64_t left = 360u + (static_cast<uint64_t>(index % 2u) * 320u);
                        uint64_t top = 380u + (static_cast<uint64_t>(index / 2u) * 48u);
                        u32string suffix = FLAG_NAME_LIST[index];
                        add_label(U"label_rich_" + suffix, U"font_" + suffix, {left, top, 142u, 38u});
                        flag_list[index] = add_control<combobox>(U"combobox_rich_" + suffix, {left + 142u, top, 162u, 38u});
                        flag_list[index]->get_item_list().assign({language.get_text(U"rich_text_inherit"), language.get_text(U"rich_text_on"), language.get_text(U"rich_text_off")});
                    }

                    for(const auto &item : {button_foreground, button_background, button_inherit_foreground, button_inherit_background})
                    {
                        bool is_background = (item == button_background) || (item == button_inherit_background);
                        bool inherit = (item == button_inherit_foreground) || (item == button_inherit_background);

                        item->on_click += [this, is_background, inherit](control_base &, event_args_t &)
                        {
                            choose_color(is_background, inherit);
                        };
                    }

                    for(const auto &item : {button_add, button_remove, button_up, button_down, button_confirm, button_cancel})
                    {
                        auto action = item->get_name().substr(7u);
                        item->set_text(language.get_text(action));

                        item->on_click += [this, action](control_base &, event_args_t &)
                        {
                            dispatch(action);
                        };
                    }

                    listbox_run->on_selection_changed += [this](control_base &, event_args_t &)
                    {
                        if(!syncing)
                        {
                            if(commit_editor())
                            {
                                refresh_list(listbox_run->get_selected_index());
                            }
                            else
                            {
                                refresh_guard guard(syncing);
                                listbox_run->set_selected_index(selected);
                            }
                        }
                    };

                    bind_designer_dialog_layout(*this, array{button_add.get(), button_remove.get(), button_up.get(), button_down.get(), button_confirm.get(), button_cancel.get()}, 16u);
                    refresh_list(run_list.empty() ? -1 : 0);
                }

                ~rich_text_dialog() override
                {
                    on_size_changed.clear();
                    listbox_run->on_selection_changed.clear();

                    for(const auto &item : {button_add, button_remove, button_up, button_down, button_confirm, button_cancel, button_foreground, button_background, button_inherit_foreground, button_inherit_background})
                    {
                        item->on_click.clear();
                    }
                }

                const vector<rich_text_t> &get_rich_text_list() const
                {
                    return run_list;
                }
        };

        static constexpr uint64_t SPLITTER_WIDTH = 8u;
        static constexpr uint64_t MINIMUM_TOOLBOX_WIDTH = 180u;
        static constexpr uint64_t MINIMUM_CANVAS_WIDTH = 320u;
        static constexpr uint64_t MINIMUM_LEFT_PANE_HEIGHT = 140u;
        static constexpr uint64_t CANVAS_PADDING = 32u;
        static constexpr uint64_t PASTE_OFFSET = 24u;
        static constexpr uint64_t TOOL_BUTTON_HEIGHT = 38u;
        static constexpr uint64_t TOOL_BUTTON_GAP = 4u;
        static constexpr uint64_t TOOLBOX_SCROLLBAR_GUTTER = 20u;
        static constexpr double DRAG_BADGE_SIZE = 20.0;
        static constexpr double DRAG_OFFSET = 16.0;
        static constexpr double DRAG_OUTLINE_THICKNESS = 2.0;
        static constexpr double DRAG_TARGET_OUTLINE_THICKNESS = 1.0;
        static constexpr double DRAG_BADGE_MARK_INSET = 5.0;
        static constexpr double DRAG_BADGE_MARK_END = DRAG_BADGE_SIZE - DRAG_BADGE_MARK_INSET;
        static constexpr uint32_t DRAG_VALID_COLOR = 0x58d68dffu;
        static constexpr uint32_t DRAG_INVALID_COLOR = 0xff6b6bffu;
        static constexpr uint32_t DRAG_PREVIEW_BACKGROUND_COLOR = 0x243348eeu;
        static constexpr uint32_t DRAG_BADGE_BACKGROUND_COLOR = 0x101b2affu;
        static constexpr double ZOOM_STEP = 1.25;
        designer_window &owner;
        designer_language language;
        designer_configuration configuration;
        design_file_monitor file_monitor;
        shared_ptr<designer_control_registry> registry;
        shared_ptr<propertygrid> grid_property;
        rectangle_t initial_window_rectangle;
        rectangle_t initial_workspace_rectangle;
        rectangle_t initial_toolbar_rectangle;
        uint64_t toolbox_width = 0u;
        uint64_t inspector_width = 0u;
        bool updating_layout = false;
        vector<document_view_t> document_list;
        vector<u32string> tool_type_list;
        vector<shared_ptr<designer_toolbox_button>> toolbox_button_list;
        unordered_map<uint64_t, tree_node *> tree_node_map;
        uint64_t outline_page = 0u;
        unordered_map<u32string, menuitem *> command_item_map;
        unordered_map<u32string, toolbar_button *> command_button_map;
        vector<design_node_t> clipboard_node_list;
        shared_ptr<uint8_t> lifetime = make_shared<uint8_t>(uint8_t{0u});
        uint64_t next_document = 1u;
        bool refreshing = false;
        bool force_close = false;
        bool close_requested = false;
        bool toolbox_drag_active = false;
        u32string toolbox_drag_type;
        u32string toolbox_drag_hand;
        double toolbox_drag_left = 0.0;
        double toolbox_drag_top = 0.0;
        shared_ptr<control> toolbox_drag_preview;
        weak_ptr<design_surface> toolbox_drag_surface;
        weak_ptr<control> watched_runtime_control;
        vector<function<void()>> runtime_unsubscribe_list;
        vector<designer_property_t> displayed_runtime_property_list;
        uint64_t runtime_revision = 0u;
        bool runtime_refresh_pending = false;
        uint64_t owner_close_subscription = 0u;
        bool owner_active = false;
        bool external_prompt_open = false;
        uint64_t activation_subscription = 0u;
        uint64_t deactivation_subscription = 0u;

        static u32string get_number_text(uint64_t value)
        {
            return form_designer_support::convert_str_to_u32str(to_string(value));
        }

        static uint64_t get_logical_coordinate(double value)
        {
            if(!isfinite(value))
            {
                throw designer_error(U"designer_number", "isfinite(value)");
            }

            double rounded = round(max(0.0, value));

            if(rounded >= static_cast<double>(numeric_limits<uint64_t>::max()))
            {
                return numeric_limits<uint64_t>::max();
            }

            return static_cast<uint64_t>(rounded);
        }

        static uint64_t get_canvas_dimension(uint64_t logical_size, double zoom)
        {
            double value = ceil(static_cast<double>(logical_size) * zoom);
            constexpr uint64_t MAXIMUM_CONTENT_DIMENSION = numeric_limits<uint64_t>::max() - CANVAS_PADDING;

            if(!isfinite(value) || (value >= static_cast<double>(MAXIMUM_CONTENT_DIMENSION)))
            {
                return numeric_limits<uint64_t>::max();
            }

            return static_cast<uint64_t>(max(0.0, value)) + CANVAS_PADDING;
        }

        void defer(function<void()> callback)
        {
            weak_ptr<uint8_t> token = lifetime;

            owner.begin_invoke([token, callback = move(callback)]()
            {
                if(!token.expired())
                {
                    callback();
                }
            });
        }

        optional<size_t> get_active_index() const
        {
            int64_t index = owner.tabcontrol_document->get_selected_index();

            if((index < 0) || (static_cast<size_t>(index) >= document_list.size()))
            {
                return nullopt;
            }

            return static_cast<size_t>(index);
        }

        document_view_t *get_active_view()
        {
            auto index = get_active_index();
            return index ? &document_list[*index] : nullptr;
        }

        bool get_is_preview_running() const
        {
            auto index = get_active_index();
            return (index && document_list[*index].preview) && !document_list[*index].preview->get_closed();
        }

        void refresh_preview_command()
        {
            bool running = get_is_preview_running();
            auto command_text = language.get_text(running ? U"stop_preview" : U"run_preview");
            auto item = command_item_map.find(U"run_preview");

            if(item != command_item_map.end())
            {
                item->second->set_text(command_text);
                item->second->set_enabled(get_active_index().has_value());
            }

            auto button = command_button_map.find(U"run_preview");

            if(button != command_button_map.end())
            {
                button->second->set_tooltip_text(command_text);
                button->second->set_icon(designer_toolbox_icon::create_command_image(running ? U"stop_preview" : U"run_preview"));
                button->second->set_enabled(get_active_index().has_value());
            }
        }

        void stop_preview(document_view_t &document_view)
        {
            if(get_active_view() == &document_view)
            {
                clear_runtime_subscription();
            }

            auto preview = document_view.preview;
            document_view.preview.reset();
            document_view.runtime_control_map.clear();
            document_view.runtime_snapshot.clear();
            document_view.runtime_locked = false;

            if(preview)
            {
                preview->on_closed.remove(document_view.preview_close_subscription);
                document_view.preview_close_subscription = 0u;

                if(!preview->get_closed())
                {
                    preview->close(true);
                }
            }
        }

        void clear_runtime_subscription()
        {
            for(const auto &unsubscribe : runtime_unsubscribe_list)
            {
                unsubscribe();
            }

            runtime_unsubscribe_list.clear();
            watched_runtime_control.reset();
            runtime_refresh_pending = false;
            runtime_revision++;
        }

        void queue_runtime_refresh()
        {
            if(runtime_refresh_pending)
            {
                return;
            }

            runtime_refresh_pending = true;
            uint64_t revision = runtime_revision;

            defer([this, revision]()
            {
                if(runtime_revision != revision)
                {
                    return;
                }

                runtime_refresh_pending = false;
                auto view = get_active_view();

                if((view && view->preview) && !view->preview->get_closed())
                {
                    refresh_runtime_properties(*view);
                }
            });
        }

        template <typename argument_type>
        void watch_runtime_event(const shared_ptr<control> &item, event_container<argument_type> &signal)
        {
            uint64_t id = signal.add([this, token = weak_ptr<uint8_t>(lifetime)](control_base &, argument_type &)
            {
                if(!token.expired())
                {
                    queue_runtime_refresh();
                }
            });

            runtime_unsubscribe_list.push_back([weak = weak_ptr<control>(item), source = &signal, id]()
            {
                if(auto retained = weak.lock())
                {
                    source->remove(id);
                }
            });
        }

        void watch_runtime_control(const shared_ptr<control> &item)
        {
            if((item || runtime_unsubscribe_list.empty()) && (watched_runtime_control.lock() == item))
            {
                return;
            }

            clear_runtime_subscription();

            if(!item)
            {
                return;
            }

            watched_runtime_control = item;
            watch_runtime_event(item, item->on_property_changed);
            watch_runtime_event(item, item->on_disposed);

            if(auto picture = dynamic_pointer_cast<image>(item))
            {
                watch_runtime_event(item, picture->on_source_changed);
            }
            else if(auto surface = dynamic_pointer_cast<window>(item))
            {
                watch_runtime_event(item, surface->on_icon_changed);
            }
            else if(auto tree = dynamic_pointer_cast<treeview>(item))
            {
                watch_runtime_event(item, tree->on_selection_changed);
                watch_runtime_event(item, tree->on_node_list_changed);
            }
            else if(auto table = dynamic_pointer_cast<grid>(item))
            {
                watch_runtime_event(item, table->on_selection_changed);
                watch_runtime_event(item, table->on_column_list_changed);
            }
            else if(auto list = dynamic_pointer_cast<listview>(item))
            {
                watch_runtime_event(item, list->on_column_list_changed);
                watch_runtime_event(item, list->on_item_list_changed);
            }
            else if(auto tabs = dynamic_pointer_cast<tabcontrol>(item))
            {
                watch_runtime_event(item, tabs->on_page_added);
                watch_runtime_event(item, tabs->on_page_removed);
            }
            else if(auto container = dynamic_pointer_cast<container_control>(item))
            {
                watch_runtime_event(item, container->on_control_added);
                watch_runtime_event(item, container->on_control_removed);

                if(auto menu_item = dynamic_pointer_cast<menuitem>(item))
                {
                    watch_runtime_event(item, menu_item->on_icon_changed);
                }
            }
        }

        uint64_t get_runtime_selection(const document_view_t &view) const
        {
            const auto &selection = view.page->get_surface()->get_selection_list();
            return selection.empty() ? view.document->get_root().key : selection.front();
        }

        void toggle_runtime_lock()
        {
            auto view = get_active_view();

            if((!view || !view->preview) || view->preview->get_closed())
            {
                return;
            }

            if(!view->runtime_locked)
            {
                unordered_map<uint64_t, vector<designer_property_t>> snapshot;

                for(const auto &[key, weak] : view->runtime_control_map)
                {
                    if(auto item = weak.lock(); item && !item->get_disposed())
                    {
                        snapshot.emplace(key, registry->get_property_list(*item, true));
                    }
                }

                view->runtime_snapshot = move(snapshot);
            }
            else
            {
                view->runtime_snapshot.clear();
            }

            view->runtime_locked = !view->runtime_locked;
            refresh_runtime_properties(*view);
        }

        static bool get_is_same_asset(const shared_ptr<const drawing_image> &first, const shared_ptr<const drawing_image> &second)
        {
            return (first == second) || ((first && second) && (((first->get_width() == second->get_width()) && (first->get_height() == second->get_height())) && (first->get_pixel_data() == second->get_pixel_data())));
        }

        static u32string encode_runtime_asset(const shared_ptr<const drawing_image> &image, bool icon)
        {
            if(!image)
            {
                return {};
            }

            if(icon)
            {
                return form_designer_support::convert_str_to_u32str(form_designer_support::encode_base64(image->encode_ico()));
            }

            return form_designer_support::convert_str_to_u32str(form_designer_support::encode_base64(design_file::encode_bitmap(*image)));
        }

        void refresh_runtime_properties(document_view_t &view)
        {
            uint64_t key = get_runtime_selection(view);
            auto found = view.runtime_control_map.find(key);
            auto item = (found == view.runtime_control_map.end()) ? shared_ptr<control>{} : found->second.lock();

            if(item && item->get_disposed())
            {
                item.reset();
            }

            watch_runtime_control(view.runtime_locked ? shared_ptr<control>{} : item);
            displayed_runtime_property_list.clear();

            if(view.runtime_locked)
            {
                auto stored = view.runtime_snapshot.find(key);

                if(stored != view.runtime_snapshot.end())
                {
                    displayed_runtime_property_list = stored->second;
                }
            }
            else if(item)
            {
                displayed_runtime_property_list = registry->get_property_list(*item, true);
            }

            if(auto design = view.page->get_surface()->get_preview_control(key); design && view.document->contains_node(key))
            {
                const auto &node = view.document->get_node(key);
                auto design_list = registry->get_property_list(*design, true);
                const auto &definition_list = registry->get_property_definition_list(node.type);

                for(auto &property : displayed_runtime_property_list)
                {
                    auto definition = ranges::find(definition_list, property.name, &designer_property_definition_t::name);
                    auto counterpart = ranges::find(design_list, property.name, &designer_property_t::name);

                    if(((((definition == definition_list.end()) || !definition->persisted) || definition->read_only) || !definition->setter) || (counterpart == design_list.end()))
                    {
                        continue;
                    }

                    if(property.role == designer_property_role_t::asset)
                    {
                        property.design_value = get_is_same_asset(property.runtime_asset, counterpart->runtime_asset) ? property.value : design_property_value_t{};
                    }
                    else
                    {
                        property.design_value = get_document_property_value(node, *counterpart);
                    }
                }
            }

            uint64_t preview_id = view.preview->get_id();

            grid_property->set_runtime_source(displayed_runtime_property_list, {preview_id, key}, view.runtime_locked, [this, token = weak_ptr<uint8_t>(lifetime)]()
            {
                if(!token.expired())
                {
                    toggle_runtime_lock();
                }
            },

            [this, token = weak_ptr<uint8_t>(lifetime), preview_id, key](const u32string &name, design_property_value_t value, const string &field, u32string &error)
            {
                auto current = token.expired() ? nullptr : get_active_view();

                if(((!current || !current->preview) || (current->preview->get_closed() || (current->preview->get_id() != preview_id))) || (get_runtime_selection(*current) != key))
                {
                    return false;
                }

                auto property = ranges::find(displayed_runtime_property_list, name, &designer_property_t::name);

                if((property == displayed_runtime_property_list.end()) || !property->design_value)
                {
                    return false;
                }

                if(property->role == designer_property_role_t::asset)
                {
                    value = encode_runtime_asset(property->runtime_asset, property->type == designer_value_type_t::icon);
                }
                else if(property->runtime_value)
                {
                    value = *property->runtime_value;
                }

                return write_selected_property(name, move(value), error, field, key);
            });
        }

        shared_ptr<tree_node> create_tree_node(const design_node_t &node, const unordered_map<uint64_t, bool> &expansion)
        {
            auto previous = expansion.find(node.key);
            auto result = make_shared<tree_node>((node.name + U" : ") + node.type, (previous == expansion.end()) || previous->second, get_number_text(node.key));
            tree_node_map.emplace(node.key, result.get());

            for(const auto &child : node.child_list)
            {
                result->get_node_list().add(create_tree_node(child, expansion));
            }

            return result;
        }

        void update_document_title(document_view_t &document_view)
        {
            u32string text = document_view.document->get_path().empty() ? document_view.document->get_root().name : document_view.document->get_path().filename().u32string();

            if(document_view.document->get_dirty())
            {
                text += U" *";
            }

            document_view.page->set_text(text);
        }

        void update_surface_extent(document_view_t &document_view)
        {
            auto root = document_view.page->get_surface()->get_preview_control(document_view.document->get_root().key)->get_absolute_rectangle();
            double zoom = document_view.page->get_surface()->get_zoom();
            auto parent_rectangle = document_view.page->get_viewport()->get_rect();
            auto viewport = designer_render_context::get_viewport_rectangle(*document_view.page->get_viewport(), render_rectangle_t{0.0, 0.0, static_cast<double>(parent_rectangle.width), static_cast<double>(parent_rectangle.height)});
            uint64_t width = max(get_canvas_dimension(root.width, zoom), static_cast<uint64_t>(viewport.width));
            uint64_t height = max(get_canvas_dimension(root.height, zoom), static_cast<uint64_t>(viewport.height));
            document_view.page->get_surface()->set_rect(rectangle_t{0u, 0u, width, height});
        }

        void update_layout()
        {
            if(updating_layout)
            {
                return;
            }

            refresh_guard guard(updating_layout);
            uint64_t width = max(owner.get_rect().width, initial_window_rectangle.width);
            uint64_t height = max(owner.get_rect().height, initial_window_rectangle.height);
            uint64_t work_width = initial_workspace_rectangle.width + (width - initial_window_rectangle.width);
            uint64_t work_height = initial_workspace_rectangle.height + (height - initial_window_rectangle.height);
            auto toolbar_rectangle = initial_toolbar_rectangle;
            toolbar_rectangle.width += width - initial_window_rectangle.width;
            owner.toolbar_command->set_rect(toolbar_rectangle);
            auto workspace_rectangle = initial_workspace_rectangle;
            workspace_rectangle.width = work_width;
            workspace_rectangle.height = work_height;
            owner.splitter_workspace->set_rect(workspace_rectangle);
            uint64_t horizontal_extent = work_width - SPLITTER_WIDTH;
            uint64_t maximum_inspector_width = ((horizontal_extent - MINIMUM_TOOLBOX_WIDTH) - MINIMUM_CANVAS_WIDTH) - SPLITTER_WIDTH;
            uint64_t minimum_inspector_width = min(grid_property->get_minimum_width(work_height), maximum_inspector_width);
            inspector_width = clamp(inspector_width, minimum_inspector_width, maximum_inspector_width);
            uint64_t maximum_toolbox_width = ((horizontal_extent - MINIMUM_CANVAS_WIDTH) - inspector_width) - SPLITTER_WIDTH;
            toolbox_width = clamp(toolbox_width, MINIMUM_TOOLBOX_WIDTH, maximum_toolbox_width);
            owner.splitter_workspace->set_split_position(static_cast<double>(toolbox_width) / static_cast<double>(horizontal_extent));
            uint64_t left_width = toolbox_width;
            uint64_t editor_width = horizontal_extent - left_width;
            owner.splitter_navigation->set_rect(rectangle_t{0u, 0u, left_width, work_height});
            owner.splitter_editor->set_rect(rectangle_t{0u, 0u, editor_width, work_height});
            uint64_t editor_extent = editor_width - SPLITTER_WIDTH;
            uint64_t center_width = editor_extent - inspector_width;
            owner.splitter_editor->set_split_position(static_cast<double>(center_width) / static_cast<double>(editor_extent));
            owner.tabcontrol_document->set_rect(rectangle_t{0u, 0u, center_width, work_height});
            grid_property->set_rect(rectangle_t{0u, 0u, inspector_width, work_height});
            uint64_t vertical_extent = work_height - SPLITTER_WIDTH;
            double minimum_vertical = static_cast<double>(MINIMUM_LEFT_PANE_HEIGHT) / static_cast<double>(vertical_extent);
            owner.splitter_navigation->set_split_position(clamp(owner.splitter_navigation->get_split_position(), minimum_vertical, 1.0 - minimum_vertical));
            uint64_t toolbox_height = static_cast<uint64_t>(round(static_cast<double>(vertical_extent) * owner.splitter_navigation->get_split_position()));
            uint64_t tree_height = vertical_extent - toolbox_height;
            owner.panel_toolbox_group->set_rect(rectangle_t{0u, 0u, left_width, toolbox_height});
            owner.panel_tree_group->set_rect(rectangle_t{0u, 0u, left_width, tree_height});
            uint64_t toolbox_header_height = owner.label_toolbox->get_rect().height;
            uint64_t tree_header_height = owner.label_object_tree->get_rect().height;
            owner.label_toolbox->set_rect(rectangle_t{0u, 0u, left_width, toolbox_header_height});
            owner.scrollpanel_toolbox->set_rect(rectangle_t{0u, toolbox_header_height, left_width, toolbox_height - toolbox_header_height});
            owner.label_object_tree->set_rect(rectangle_t{0u, 0u, left_width, tree_header_height});
            owner.treeview_object->set_rect(rectangle_t{0u, tree_header_height, left_width, tree_height - tree_header_height});

            for(const auto &button : toolbox_button_list)
            {
                auto rectangle = button->get_rect();
                rectangle.width = left_width - TOOLBOX_SCROLLBAR_GUTTER;
                button->set_rect(rectangle);
            }

            for(auto &document_view : document_list)
            {
                document_view.page->get_viewport()->set_rect(rectangle_t{0u, 0u, center_width, work_height - owner.tabcontrol_document->get_tab_size()});
                update_surface_extent(document_view);
            }
        }

        void refresh_inspector()
        {
            if(refreshing)
            {
                return;
            }

            refresh_guard guard(refreshing);
            auto document_view = get_active_view();
            bool running = (document_view && document_view->preview) && !document_view->preview->get_closed();

            if(auto previous = get_document_view(outline_page))
            {
                previous->outline_expansion_map.clear();

                for(const auto &[key, node] : tree_node_map)
                {
                    previous->outline_expansion_map.emplace(key, node->get_expanded());
                }
            }

            tree_node_map.clear();
            outline_page = document_view ? document_view->page->get_id() : 0u;
            vector<designer_property_t> property_list;
            vector<uint64_t> source_id_list;

            if(document_view != nullptr)
            {
                update_document_title(*document_view);
                update_surface_extent(*document_view);
                auto root = create_tree_node(document_view->document->get_root(), document_view->outline_expansion_map);
                owner.treeview_object->get_node_list().assign({move(root)});
                auto selected = document_view->page->get_surface()->get_selection_list();

                if(!selected.empty())
                {
                    source_id_list.push_back(document_view->page->get_surface()->get_id());
                }

                for(uint64_t key : selected)
                {
                    if(document_view->page->get_surface()->get_preview_control(key))
                    {
                        source_id_list.push_back(key);
                    }
                }

                if(!selected.empty() && document_view->document->contains_node(selected.front()))
                {
                    uint64_t key = selected.front();
                    owner.treeview_object->set_selected_node(tree_node_map.at(key));
                }

                if((!running && !selected.empty()) && document_view->document->contains_node(selected.front()))
                {
                    uint64_t key = selected.front();
                    const auto &node = document_view->document->get_node(key);
                    auto item = document_view->page->get_surface()->get_preview_control(key);
                    property_list = registry->get_property_list(*item);

                    for(auto &property : property_list)
                    {
                        if(property.role == designer_property_role_t::identity)
                        {
                            property.value = node.name;
                            property.read_only = (key == document_view->document->get_root().key) || (registry->get_registration(node.type).node_type == designer_node_type_t::surface);
                        }
                        else
                        {
                            property.value = get_document_property_value(node, property);
                        }
                    }

                    if(registry->get_registration(node.type).node_type == designer_node_type_t::surface)
                    {
                        bool has_menu = ranges::any_of(node.child_list, [this](const design_node_t &child)
                        {
                            return (registry->get_registration(child.type).node_type == designer_node_type_t::menu) && (!child.property_map.contains(registry->get_property_name(child.type, designer_property_role_t::visibility)) || child.property_map.get_property<bool>(registry->get_property_name(child.type, designer_property_role_t::visibility)));
                        });

                        designer_property_t property{U"menu_enabled", has_menu, false};
                        property.type = designer_value_type_t::boolean;
                        property.editor = designer_editor_type_t::boolean;
                        property.choice_list[""] = {true, false};
                        property_list.push_back(move(property));
                    }

                    if(selected.size() > size_t{1u})
                    {
                        vector<unordered_map<u32string, designer_property_t>> other_property_map_list;

                        for(size_t index = 1u;index < selected.size();index++)
                        {
                            unordered_map<u32string, designer_property_t> property_map;

                            if(document_view->document->contains_node(selected[index]))
                            {
                                const auto &other_node = document_view->document->get_node(selected[index]);
                                auto other_list = registry->get_property_list(*document_view->page->get_surface()->get_preview_control(selected[index]));

                                for(auto &property : other_list)
                                {
                                    property.value = get_document_property_value(other_node, property);
                                    property_map.emplace(property.name, move(property));
                                }
                            }

                            other_property_map_list.push_back(move(property_map));
                        }

                        property_list.erase(remove_if(property_list.begin(), property_list.end(), [&other_property_map_list](designer_property_t &property)
                        {
                            if(!property.action.empty())
                            {
                                return true;
                            }

                            if(property.role == designer_property_role_t::identity)
                            {
                                property.read_only = true;
                            }

                            bool mixed = false;

                            for(const auto &other_property_map : other_property_map_list)
                            {
                                auto found = other_property_map.find(property.name);

                                if((found == other_property_map.end()) || (((found->second.value.index() != property.value.index()) || (found->second.type != property.type)) || ((found->second.editor != property.editor) || (found->second.action != property.action))))
                                {
                                    return true;
                                }

                                mixed = mixed || (found->second.value != property.value);
                                property.read_only = property.read_only || found->second.read_only;
                            }

                            property.mixed = mixed;
                            return false;
                        }),
                        property_list.end());
                    }
                }
            }
            else
            {
                owner.treeview_object->get_node_list().clear();
            }

            if(running)
            {
                refresh_runtime_properties(*document_view);
            }
            else
            {
                clear_runtime_subscription();
                displayed_runtime_property_list.clear();

                grid_property->set_source(property_list, [this](const u32string &name, design_property_value_t value, const string &field, u32string &error)
                {
                    return set_selected_property(name, move(value), error, field);
                },
                source_id_list);
            }

            if(grid_property->get_rect().width < grid_property->get_minimum_width(grid_property->get_rect().height))
            {
                update_layout();
            }

            auto update_enabled = [document_view](const auto &command_map)
            {
                for(const auto &[command, item] : command_map)
                {
                    bool enabled = document_view || ((((command == U"file") || (command == U"new_file")) || (command == U"open_file")) || (command == U"exit"));

                    if(document_view && (command == U"undo"))
                    {
                        enabled = document_view->document->get_can_undo();
                    }
                    else if(document_view && (command == U"redo"))
                    {
                        enabled = document_view->document->get_can_redo();
                    }

                    item->set_enabled(enabled);
                }
            };

            update_enabled(command_item_map);
            update_enabled(command_button_map);

            for(const auto &item : toolbox_button_list)
            {
                item->set_enabled(document_view != nullptr);
            }

            command_item_map.at(U"move_file")->set_enabled((document_view != nullptr) && !document_view->document->get_path().empty());
            bool can_rename = (document_view != nullptr) && (document_view->page->get_surface()->get_selection_list().size() == size_t{1u});

            if(can_rename)
            {
                can_rename = document_view->page->get_surface()->get_selection_list().front() != document_view->document->get_root().key;
            }

            command_item_map.at(U"rename")->set_enabled(can_rename);
            refresh_preview_command();
        }

        void show_dialog(const shared_ptr<window> &dialog_window)
        {
            dialog_window->set_physical_scale(owner.get_physical_scale());
            dialog_window->show_dialog(owner);
        }

        shared_ptr<window> get_dialog_owner()
        {
            if(owner.get_closed() || owner.get_disposed())
            {
                return {};
            }

            return dynamic_pointer_cast<window>(owner.shared_from_this());
        }

        void show_error_message(const u32string &message)
        {
            auto target = get_dialog_owner();

            if(target)
            {
                messagebox(message, language.get_text(U"error"), vector<messagebox_button_t>{{U"ok", language.get_text(U"confirm")}}, messagebox_icon_t::error, U"ok");
            }
        }

        void report_error(const exception &error)
        {
            show_error_message(language.get_error_text(error));
        }

        document_view_t *get_document_view(uint64_t page)
        {
            auto found = ranges::find_if(document_list, [page](const auto &view)
            {
                return view.page->get_id() == page;
            });

            return (found == document_list.end()) ? nullptr : &(*found);
        }

        document_view_t *get_document_view(const shared_ptr<design_document> &document)
        {
            auto found = ranges::find(document_list, document, &document_view_t::document);
            return (found == document_list.end()) ? nullptr : &(*found);
        }

        static bool is_same_file_content(const design_file_fingerprint_t &first, const design_file_fingerprint_t &second)
        {
            return (first.metadata.exists == second.metadata.exists) && (!first.metadata.exists || ((first.metadata.file_size == second.metadata.file_size) && (first.hash == second.hash)));
        }

        static design_file_watch_t get_file_watch(const document_view_t &view)
        {
            return {view.page->get_id(), view.file_revision, view.document->get_path(), view.observed_file};
        }

        design_file_monitor::receiver_t post_file_result(design_file_monitor::receiver_t receiver)
        {
            auto weak_owner = owner.weak_from_this();
            weak_ptr<uint8_t> token = lifetime;

            return [weak_owner, token, receiver = move(receiver)](design_file_change_t result)
            {
                if(auto target = weak_owner.lock())
                {
                    target->begin_invoke([token, receiver, result = move(result)]() mutable
                    {
                        if(!token.expired())
                        {
                            receiver(move(result));
                        }
                    });
                }
            };
        }

        void update_file_monitor(bool check_now)
        {
            if((owner.get_closed() || owner.get_disposed()) || owner.weak_from_this().expired())
            {
                return;
            }

            vector<design_file_watch_t> watch_list;
            auto active = get_active_view();

            for(bool active_first : {true, false})
            {
                for(const auto &view : document_list)
                {
                    if((((&view == active) == active_first) && !view.save_pending) && !view.document->get_path().empty())
                    {
                        watch_list.push_back(get_file_watch(view));
                    }
                }
            }

            file_monitor.set_watch_list(move(watch_list), post_file_result([this](design_file_change_t result)
            {
                apply_file_observation(move(result));
            }),
            check_now);
        }

        void reset_file_watch(document_view_t &view)
        {
            view.observed_file = view.document->get_disk_fingerprint();
            view.pending_file.reset();
            view.file_revision++;
        }

        void apply_file_observation(design_file_change_t result)
        {
            auto view = get_document_view(result.watch.page);

            if((((!view || view->save_pending) || !result.snapshot) || (view->file_revision != result.watch.revision)) || (view->document->get_path() != result.watch.path))
            {
                return;
            }

            auto fingerprint = result.snapshot->fingerprint;
            bool same = view->observed_file && is_same_file_content(*view->observed_file, fingerprint);
            view->observed_file = fingerprint;
            view->file_revision++;

            if(same)
            {
                if(view->pending_file)
                {
                    view->pending_file->fingerprint = fingerprint;
                }
            }
            else
            {
                const auto &saved = view->document->get_disk_fingerprint();
                view->document->set_disk_missing(!fingerprint.metadata.exists);

                if(saved && is_same_file_content(*saved, fingerprint))
                {
                    view->pending_file.reset();
                }
                else
                {
                    view->pending_file = make_shared<design_file_snapshot_t>(move(*result.snapshot));
                }

                update_document_title(*view);
            }

            update_file_monitor(false);
            present_pending_file_change();
        }

        void restore_file_owner()
        {
            if(((!owner_active && owner.get_visible()) && !owner.get_closed()) && !owner.get_disposed())
            {
                try
                {
                    owner.activate();
                }
                catch(const engine_error &error)
                {
                    if(error.get_key() != error_key_t::window_activation_failed)
                    {
                        throw;
                    }
                }
            }
        }

        bool ask_file_question(const u32string &key, const filesystem::path &path)
        {
            auto target = get_dialog_owner();

            if(!target || !target->get_visible())
            {
                return false;
            }

            refresh_guard guard(external_prompt_open);
            auto message = (language.get_text(key) + U"\n") + path.filename().u32string();
            auto answer = messagebox(message, language.get_text(U"designer_external_title"), vector<messagebox_button_t>{{U"yes", language.get_text(U"designer_external_yes")}, {U"no", language.get_text(U"designer_external_no")}}, messagebox_icon_t::question, U"no", target.get());
            restore_file_owner();
            return answer == U"yes";
        }

        void show_file_notice(const u32string &message, const u32string &caption, messagebox_icon_t notice_icon)
        {
            auto target = get_dialog_owner();

            if(target && owner_active)
            {
                refresh_guard guard(external_prompt_open);
                messagebox(message, caption, vector<messagebox_button_t>{{U"ok", language.get_text(U"confirm")}}, notice_icon, U"ok", target.get());
                restore_file_owner();
            }
        }

        void reload_external_document(document_view_t &view, const design_file_snapshot_t &snapshot)
        {
            design_document replacement;
            replacement.load_snapshot(view.document->get_path(), snapshot);
            auto surface = view.page->get_surface();
            surface->cancel_interaction();
            view.document->swap_document(replacement);

            try
            {
                surface->set_document(view.document, registry);
            }
            catch(...)
            {
                view.document->swap_document(replacement);
                throw;
            }

            stop_preview(view);
            reset_file_watch(view);
            refresh_inspector();
            update_file_monitor(false);
        }

        void present_pending_file_change()
        {
            auto view = get_active_view();

            if((((!view || !owner_active) || external_prompt_open) || owner.get_closed()) || owner.get_disposed())
            {
                return;
            }

            if(view->ready_save)
            {
                auto resume = exchange(view->ready_save, {});
                resume();
                return;
            }

            if(view->save_pending || !view->pending_file)
            {
                return;
            }

            auto pending = view->pending_file;
            auto path = view->document->get_path();

            if(!pending->fingerprint.metadata.exists)
            {
                view->pending_file.reset();
                auto message = (language.get_text(U"designer_external_missing") + U"\n") + path.filename().u32string();
                show_file_notice(message, language.get_text(U"designer_external_title"), messagebox_icon_t::warning);
                return;
            }

            auto page = view->page->get_id();
            auto document = view->document;
            weak_ptr<uint8_t> token = lifetime;
            bool reload = ask_file_question(document->get_dirty() ? U"designer_external_reload_dirty" : U"designer_external_reload_clean", path);

            if((token.expired() || owner.get_closed()) || owner.get_disposed())
            {
                return;
            }

            view = get_document_view(page);

            if(((!view || (view != get_active_view())) || view->save_pending) || !view->pending_file)
            {
                return;
            }

            if(!is_same_file_content(view->pending_file->fingerprint, pending->fingerprint))
            {
                defer([this]()
                {
                    present_pending_file_change();
                });

                return;
            }

            pending = exchange(view->pending_file, {});

            if(!reload)
            {
                return;
            }

            try
            {
                reload_external_document(*view, *pending);
            }
            catch(const exception &error)
            {
                auto message = (language.get_text(U"designer_external_reload_failed") + U"\n") + language.get_error_text(error);
                show_file_notice(message, language.get_text(U"error"), messagebox_icon_t::error);
            }
        }

        bool select_open_path(const filesystem::path &path, const shared_ptr<design_document> &except = {})
        {
            auto normalized = filesystem::weakly_canonical(path);

            for(size_t index = 0u;index < document_list.size();index++)
            {
                const auto &document = document_list[index].document;
                const auto &existing = document->get_path();

                if(((document != except) && !existing.empty()) && (design_file::is_same_path(existing, path) || design_file::is_same_path(filesystem::weakly_canonical(existing), normalized)))
                {
                    owner.tabcontrol_document->set_selected_index(static_cast<int64_t>(index));
                    update_file_monitor(true);
                    return true;
                }
            }

            return false;
        }

        bool persist_document(const shared_ptr<design_document> &document, const filesystem::path &target, bool move_file_requested, const design_file_fingerprint_t *expected = nullptr)
        {
            auto view = get_document_view(document);

            if((!view || owner.get_closed()) || owner.get_disposed())
            {
                return false;
            }

            view->page->get_surface()->cancel_interaction();

            if(move_file_requested)
            {
                document->move_file(target, expected);
            }
            else
            {
                document->save(target, expected);
            }

            view->save_pending = false;
            reset_file_watch(*view);
            update_file_monitor(false);
            update_document_title(*view);
            refresh_all_document(document);
            return true;
        }

        static design_file_fingerprint_t get_checked_fingerprint(const design_file_change_t &result)
        {
            return result.snapshot ? result.snapshot->fingerprint : result.watch.fingerprint.value_or(design_file_fingerprint_t{});
        }

        static bool has_save_conflict(const document_view_t &view, const design_file_fingerprint_t &fingerprint)
        {
            const auto &saved = view.document->get_disk_fingerprint();
            return fingerprint.metadata.exists && (!saved || !is_same_file_content(*saved, fingerprint));
        }

        bool complete_file_save(const shared_ptr<design_document> &document, const filesystem::path &target, bool move_file_requested, design_file_change_t result)
        {
            auto view = get_document_view(document);

            if((((!view || owner.get_closed()) || owner.get_disposed()) || (view->file_revision != result.watch.revision)) || (document->get_path() != result.watch.path))
            {
                return false;
            }

            if(result.error)
            {
                view->save_pending = false;
                update_file_monitor(false);
                rethrow_exception(result.error);
            }

            auto fingerprint = get_checked_fingerprint(result);

            if(has_save_conflict(*view, fingerprint))
            {
                weak_ptr<uint8_t> token = lifetime;
                bool overwrite = ask_file_question(U"designer_external_overwrite", result.watch.path);

                if((token.expired() || owner.get_closed()) || owner.get_disposed())
                {
                    return false;
                }

                view = get_document_view(document);

                if(!view || (view->file_revision != result.watch.revision))
                {
                    return false;
                }

                if(!overwrite)
                {
                    view->observed_file = fingerprint;
                    view->pending_file.reset();
                    view->file_revision++;
                    view->save_pending = false;
                    update_file_monitor(false);
                    return false;
                }
            }

            return persist_document(document, target, move_file_requested, &fingerprint);
        }

        void request_file_save(const shared_ptr<design_document> &document, filesystem::path target, bool move_file_requested, function<void()> continuation)
        {
            auto view = get_document_view(document);

            if(!view || view->save_pending)
            {
                close_requested = false;
                return;
            }

            if(select_open_path(target, document))
            {
                close_requested = false;
                return;
            }

            restore_file_owner();

            if(!move_file_requested && (document->get_path().empty() || !design_file::is_same_path(document->get_path(), target)))
            {
                auto snapshot = design_file::inspect_file(target, {}, false);
                weak_ptr<uint8_t> token = lifetime;

                if(snapshot->fingerprint.metadata.exists && !ask_file_question(U"designer_external_overwrite", target))
                {
                    close_requested = false;
                    return;
                }

                if(token.expired())
                {
                    return;
                }

                if(persist_document(document, target, false, &snapshot->fingerprint) && continuation)
                {
                    continuation();
                }

                return;
            }

            auto watch = get_file_watch(*view);
            watch.fingerprint.reset();

            if(owner.weak_from_this().expired())
            {
                auto snapshot = design_file::inspect_file(watch.path, {}, false);

                if(complete_file_save(document, target, move_file_requested, {move(watch), move(snapshot), {}}) && continuation)
                {
                    continuation();
                }

                return;
            }

            view->save_pending = true;
            update_file_monitor(false);

            try
            {
                design_file_monitor::request_check(move(watch), post_file_result([this, document, target = move(target), move_file_requested, continuation = move(continuation)](design_file_change_t result) mutable
                {
                    if(auto current = get_document_view(document); ((current && current->save_pending) && !owner.get_closed()) && !owner.get_disposed())
                    {
                        bool requires_prompt = result.error || has_save_conflict(*current, get_checked_fingerprint(result));
                        current->ready_save = [this, document, target, move_file_requested, continuation = move(continuation), result = move(result)]() mutable
                        {
                            try
                            {
                                if(!complete_file_save(document, target, move_file_requested, move(result)))
                                {
                                    close_requested = false;

                                    if(auto view = get_document_view(document))
                                    {
                                        view->close_after_save = false;
                                    }
                                }
                                else if(auto view = get_document_view(document); view && exchange(view->close_after_save, false))
                                {
                                    remove_document(document);
                                }
                                else if(continuation)
                                {
                                    continuation();
                                }
                            }
                            catch(const exception &error)
                            {
                                close_requested = false;

                                if(auto view = get_document_view(document))
                                {
                                    view->save_pending = false;
                                    view->close_after_save = false;
                                }

                                update_file_monitor(true);
                                report_error(error);
                            }
                        };

                        if(requires_prompt)
                        {
                            present_pending_file_change();
                        }
                        else
                        {
                            auto resume = exchange(current->ready_save, {});
                            resume();
                        }
                    }
                }));
            }
            catch(...)
            {
                view->save_pending = false;
                update_file_monitor(false);
                throw;
            }
        }

        void refresh_document(document_view_t &document_view)
        {
            document_view.page->get_surface()->rebuild_preview();
            refresh_inspector();
        }

        void refresh_all_document(const shared_ptr<design_document> &document)
        {
            for(auto &document_view : document_list)
            {
                if(document_view.document == document)
                {
                    if(document_view.preview && (document_view.preview->get_name() != document->get_root().name))
                    {
                        stop_preview(document_view);
                    }

                    refresh_document(document_view);
                    break;
                }
            }
        }

        void prompt_file(bool save, bool save_as_requested, function<void()> continuation = {}, bool move_file_requested = false)
        {
            weak_ptr<uint8_t> token = lifetime;

            try
            {
                auto document = get_active_document();

                if(save && !document)
                {
                    return;
                }

                if(((save && !save_as_requested) && !move_file_requested) && !document->get_path().empty())
                {
                    request_file_save(document, document->get_path(), false, move(continuation));
                    return;
                }

                auto target = get_dialog_owner();

                if(!target)
                {
                    return;
                }

                auto dialog_title = language.get_text(move_file_requested ? U"move_file" : (save ? U"save_as" : U"open_file"));
                vector<file_filter_t> filter_list{{language.get_text(U"design_file_filter"), {U"*.easyvruifrm"}}, {language.get_text(U"all_file_filter"), {U"*.*"}}};
                auto initial_directory = configuration.get_last_directory();

                if(initial_directory.empty() && document)
                {
                    initial_directory = document->get_path().parent_path();
                }

                u32string filename;

                if(save)
                {
                    filename = document->get_path().empty() ? (document->get_root().name + U".easyvruifrm") : document->get_path().filename().u32string();
                }

                auto directory = make_shared<filesystem::path>(initial_directory);
                auto filter_index = make_shared<size_t>(0u);

                auto directory_changed = [directory](const filesystem::path &value)
                {
                    *directory = value;
                };

                auto filter_changed = [filter_index](size_t value)
                {
                    *filter_index = value;
                };

                optional<filesystem::path> selected;

                while(true)
                {
                    if(save)
                    {
                        auto confirm_text = move_file_requested ? language.get_text(U"move") : u32string{};
                        selected = file_save_dialog(dialog_title, *directory, filename, filter_list, *filter_index, U"easyvruifrm", false, confirm_text, target.get(), directory_changed, filter_changed);
                    }
                    else
                    {
                        auto selection = file_open_dialog(dialog_title, *directory, filename, filter_list, *filter_index, false, {}, target.get(), directory_changed, filter_changed);

                        if(!selection.empty())
                        {
                            selected = selection.front();
                        }
                    }

                    if(token.expired())
                    {
                        return;
                    }

                    if(target->get_closed() || target->get_disposed())
                    {
                        close_requested = false;
                        return;
                    }

                    if(!directory->empty())
                    {
                        configuration.set_last_directory(*directory);
                    }

                    if(!selected)
                    {
                        close_requested = false;
                        return;
                    }

                    if(!move_file_requested)
                    {
                        break;
                    }

                    error_code error;
                    bool exists = filesystem::exists(*selected, error);
                    bool same = (!error && exists) && filesystem::equivalent(document->get_path(), *selected, error);

                    if(error)
                    {
                        close_requested = false;
                        show_error_message(get_user_error_message(error));
                        return;
                    }

                    if(!exists || same)
                    {
                        break;
                    }

                    show_error_message(language.get_text(U"designer_move_target_exists"));

                    if(token.expired())
                    {
                        return;
                    }

                    if(target->get_closed() || target->get_disposed())
                    {
                        close_requested = false;
                        return;
                    }

                    filename = selected->filename().u32string();
                }

                filesystem::path path = *selected;
                configuration.set_last_directory(path.parent_path());

                if(save)
                {
                    if(path.extension().empty())
                    {
                        path += ".easyvruifrm";
                    }

                    auto reason = design_document::get_save_error(path);

                    if(!reason.empty())
                    {
                        close_requested = false;
                        show_error_message(language.get_text(reason));
                        return;
                    }

                    request_file_save(document, move(path), move_file_requested, move(continuation));
                    return;
                }
                else
                {
                    if(!open_document(path, true))
                    {
                        return;
                    }
                }

                if(continuation)
                {
                    continuation();
                }
            }
            catch(const exception &error)
            {
                if(!token.expired())
                {
                    close_requested = false;
                    report_error(error);
                }
            }
        }

        void run_transaction(document_view_t &document_view, const function<void()> &operation)
        {
            document_view.page->get_surface()->cancel_interaction();
            document_view.document->begin_transaction();

            try
            {
                operation();
                document_view.page->get_surface()->rebuild_preview();
                document_view.document->commit_transaction();
            }
            catch(...)
            {
                document_view.document->rollback_transaction();
                document_view.page->get_surface()->rebuild_preview();
                throw;
            }

            refresh_inspector();
        }

        void cancel_toolbox_drag()
        {
            bool was_active = toolbox_drag_active;
            auto hand = toolbox_drag_hand;
            auto type = toolbox_drag_type;
            toolbox_drag_active = false;
            toolbox_drag_preview.reset();
            toolbox_drag_surface.reset();
            toolbox_drag_type.clear();
            toolbox_drag_hand.clear();

            if(was_active)
            {
                for(const auto &button : toolbox_button_list)
                {
                    if((button->get_name() == (U"button_tool_" + type)) && !button->get_disposed())
                    {
                        designer_render_context::cancel_pointer_capture(*button, hand);
                        break;
                    }
                }

                owner.invalidate();
            }
        }

        bool get_toolbox_placement(render_rectangle_t &placement, render_rectangle_t &parent_rectangle) const
        {
            auto surface = toolbox_drag_surface.lock();
            auto active = get_active_surface();

            if((!surface || (surface != active)) || !toolbox_drag_preview)
            {
                return false;
            }

            auto surface_clip_rectangle = designer_render_context::get_clipped_rectangle(*surface);

            if(((toolbox_drag_left < static_cast<double>(surface_clip_rectangle.left)) || (toolbox_drag_left >= static_cast<double>(surface_clip_rectangle.left + surface_clip_rectangle.width))) || ((toolbox_drag_top < static_cast<double>(surface_clip_rectangle.top)) || (toolbox_drag_top >= static_cast<double>(surface_clip_rectangle.top + surface_clip_rectangle.height))))
            {
                return false;
            }

            auto origin = designer_render_context::get_unclipped_rectangle(*surface);
            rectangle_t rectangle;
            uint64_t parent_key = 0u;

            if(!surface->get_control_placement(toolbox_drag_type, toolbox_drag_left - origin.left, toolbox_drag_top - origin.top, parent_key, rectangle))
            {
                return false;
            }

            auto parent_instance = surface->get_preview_control(parent_key);
            auto parent_bounds = designer_render_context::get_unclipped_rectangle(*parent_instance);
            auto parent_clip = designer_render_context::get_clipped_rectangle(*parent_instance);

            if(auto root_window = dynamic_pointer_cast<window>(parent_instance))
            {
                parent_bounds = designer_render_context::get_client_rectangle(*root_window);
                parent_clip = {get_logical_coordinate(parent_bounds.left), get_logical_coordinate(parent_bounds.top), get_logical_coordinate(parent_bounds.width), get_logical_coordinate(parent_bounds.height)};
            }

            auto design = surface->get_design_rectangle();
            double zoom = surface->get_zoom();
            parent_rectangle = render_rectangle_t{(origin.left + design.left) + (static_cast<double>(parent_clip.left) * zoom), (origin.top + design.top) + (static_cast<double>(parent_clip.top) * zoom), static_cast<double>(parent_clip.width) * zoom, static_cast<double>(parent_clip.height) * zoom};
            placement = render_rectangle_t{(origin.left + design.left) + ((parent_bounds.left + static_cast<double>(rectangle.left)) * zoom), (origin.top + design.top) + ((parent_bounds.top + static_cast<double>(rectangle.top)) * zoom), static_cast<double>(rectangle.width) * zoom, static_cast<double>(rectangle.height) * zoom};
            return true;
        }

        void render_toolbox_drag(render_context &context) const
        {
            if(!toolbox_drag_active || !toolbox_drag_preview)
            {
                return;
            }

            render_rectangle_t placement;
            render_rectangle_t parent_rectangle;
            bool valid = get_toolbox_placement(placement, parent_rectangle);
            auto surface = toolbox_drag_surface.lock();
            double zoom = (valid && surface) ? surface->get_zoom() : 1.0;
            uint32_t color = valid ? DRAG_VALID_COLOR : DRAG_INVALID_COLOR;
            auto body = owner.get_client_rectangle();

            if(!valid)
            {
                auto rectangle = toolbox_drag_preview->get_rect();
                placement = render_rectangle_t{toolbox_drag_left + DRAG_OFFSET, toolbox_drag_top + DRAG_OFFSET, static_cast<double>(rectangle.width), static_cast<double>(rectangle.height)};
                placement.left = clamp(placement.left, body.left, max(body.left, (body.left + body.width) - placement.width));
                placement.top = clamp(placement.top, owner.get_content_top(), max(owner.get_content_top(), (body.top + body.height) - placement.height));
            }

            designer_render_context overlay(context, 0.0, 0.0, 1.0, {});
            overlay.push_clip(body);

            if(valid)
            {
                auto surface_clip_rectangle = designer_render_context::get_clipped_rectangle(*surface);
                overlay.push_clip(render_rectangle_t{static_cast<double>(surface_clip_rectangle.left), static_cast<double>(surface_clip_rectangle.top), static_cast<double>(surface_clip_rectangle.width), static_cast<double>(surface_clip_rectangle.height)});
                overlay.outline(parent_rectangle, DRAG_VALID_COLOR, DRAG_TARGET_OUTLINE_THICKNESS);
                overlay.push_clip(parent_rectangle);
            }
            {
                designer_render_context renderer(overlay, placement.left, placement.top, zoom, language.get_text(U"control_screen"));
                overlay.fill(placement, DRAG_PREVIEW_BACKGROUND_COLOR);
                renderer.render_control(*toolbox_drag_preview);
                overlay.outline(placement, color, DRAG_OUTLINE_THICKNESS);
            }

            if(valid)
            {
                overlay.pop_clip();
                overlay.pop_clip();
            }

            double badge_left = clamp(toolbox_drag_left - DRAG_BADGE_SIZE, body.left, max(body.left, (body.left + body.width) - DRAG_BADGE_SIZE));
            double badge_top = clamp(toolbox_drag_top - DRAG_BADGE_SIZE, owner.get_content_top(), max(owner.get_content_top(), (body.top + body.height) - DRAG_BADGE_SIZE));
            render_rectangle_t badge{badge_left, badge_top, DRAG_BADGE_SIZE, DRAG_BADGE_SIZE};
            overlay.fill(badge, DRAG_BADGE_BACKGROUND_COLOR);
            overlay.outline(badge, color, DRAG_OUTLINE_THICKNESS);
            double badge_center_left = badge_left + (DRAG_BADGE_SIZE * 0.5);
            double badge_center_top = badge_top + (DRAG_BADGE_SIZE * 0.5);
            overlay.draw_line(badge_left + DRAG_BADGE_MARK_INSET, badge_center_top, badge_left + DRAG_BADGE_MARK_END, badge_center_top, color, DRAG_OUTLINE_THICKNESS);

            if(valid)
            {
                overlay.draw_line(badge_center_left, badge_top + DRAG_BADGE_MARK_INSET, badge_center_left, badge_top + DRAG_BADGE_MARK_END, color, DRAG_OUTLINE_THICKNESS);
            }
        }

        void bind_menu_command(menuitem &item, const u32string &command)
        {
            item.set_text(language.get_text(command));

            item.on_click += [this, command](control_base &, event_args_t &)
            {
                execute_command(command);
            };

            command_item_map.insert_or_assign(command, &item);
        }

        void create_menu()
        {
            bind_menu_command(*owner.menuitem_file, U"file");
            bind_menu_command(*owner.menuitem_new_file, U"new_file");
            bind_menu_command(*owner.menuitem_open_file, U"open_file");
            bind_menu_command(*owner.menuitem_save_file, U"save_file");
            bind_menu_command(*owner.menuitem_save_as, U"save_as");
            bind_menu_command(*owner.menuitem_move_file, U"move_file");
            bind_menu_command(*owner.menuitem_close_file, U"close_file");
            bind_menu_command(*owner.menuitem_exit, U"exit");
            bind_menu_command(*owner.menuitem_edit, U"edit");
            bind_menu_command(*owner.menuitem_undo, U"undo");
            bind_menu_command(*owner.menuitem_redo, U"redo");
            bind_menu_command(*owner.menuitem_cut, U"cut");
            bind_menu_command(*owner.menuitem_copy, U"copy");
            bind_menu_command(*owner.menuitem_paste, U"paste");
            bind_menu_command(*owner.menuitem_remove, U"remove");
            bind_menu_command(*owner.menuitem_select_all, U"select_all");
            bind_menu_command(*owner.menuitem_rename, U"rename");
            bind_menu_command(*owner.menuitem_view, U"view");
            bind_menu_command(*owner.menuitem_zoom_in, U"zoom_in");
            bind_menu_command(*owner.menuitem_zoom_out, U"zoom_out");
            bind_menu_command(*owner.menuitem_zoom_reset, U"zoom_reset");
            bind_menu_command(*owner.menuitem_layout, U"layout_menu");
            bind_menu_command(*owner.menuitem_alignment, U"alignment");
            bind_menu_command(*owner.menuitem_align_edge, U"align_edge");
            bind_menu_command(*owner.menuitem_align_left, U"align_left");
            bind_menu_command(*owner.menuitem_align_top, U"align_top");
            bind_menu_command(*owner.menuitem_align_right, U"align_right");
            bind_menu_command(*owner.menuitem_align_bottom, U"align_bottom");
            bind_menu_command(*owner.menuitem_align_center_menu, U"align_center_menu");
            bind_menu_command(*owner.menuitem_align_center, U"align_center");
            bind_menu_command(*owner.menuitem_align_horizontal, U"align_horizontal");
            bind_menu_command(*owner.menuitem_align_vertical, U"align_vertical");
            bind_menu_command(*owner.menuitem_size, U"size_menu");
            bind_menu_command(*owner.menuitem_same_width, U"same_width");
            bind_menu_command(*owner.menuitem_same_height, U"same_height");
            bind_menu_command(*owner.menuitem_spacing, U"spacing_menu");
            bind_menu_command(*owner.menuitem_distribute_horizontal, U"distribute_horizontal");
            bind_menu_command(*owner.menuitem_distribute_vertical, U"distribute_vertical");
            bind_menu_command(*owner.menuitem_order, U"order_menu");
            bind_menu_command(*owner.menuitem_bring_front, U"bring_front");
            bind_menu_command(*owner.menuitem_send_back, U"send_back");
            bind_menu_command(*owner.menuitem_export, U"menu_export");
            bind_menu_command(*owner.menuitem_export_python, U"export_python");
            bind_menu_command(*owner.menuitem_export_cpp, U"export_cpp");
            bind_menu_command(*owner.menuitem_execution, U"execution");
            bind_menu_command(*owner.menuitem_run_preview, U"run_preview");
        }

        void add_document(shared_ptr<design_document> document)
        {
            u32string suffix = get_number_text(next_document++);
            document_view_t document_view;
            document_view.document = move(document);
            reset_file_watch(document_view);
            auto page = make_shared<document_page>(U"tabpage_document_" + suffix, document_view.document, registry);
            document_view.page = page;

            document_view.page->get_surface()->command_handler = [this](const u32string &command)
            {
                execute_command(command);
            };

            document_view.page->get_surface()->on_selection_changed += [this](control_base &, event_args_t &)
            {
                defer([this]()
                {
                    refresh_inspector();
                });
            };

            document_view.page->get_surface()->on_design_changed += [this](control_base &, event_args_t &)
            {
                defer([this]()
                {
                    refresh_inspector();
                });
            };

            document_view.page->get_surface()->on_error += [this](control_base &, render_error_event_args_t &event)
            {
                show_error_message(event.message.empty() ? language.get_text(U"designer_preview_failed") : form_designer_support::convert_str_to_u32str(event.message));
            };

            refreshing = true;
            document_list.push_back(document_view);
            document_view.page->set_text(document_view.document->get_root().name);
            owner.tabcontrol_document->get_page_list().add(document_view.page);
            owner.tabcontrol_document->set_selected_index(static_cast<int64_t>(document_list.size()) - int64_t{1});
            refreshing = false;
            document_view.page->get_surface()->set_selection_list({document_view.document->get_root().key});
            update_layout();
            refresh_inspector();
            update_file_monitor(true);
        }

        vector<uint64_t> get_top_selection(const document_view_t &document_view) const
        {
            vector<uint64_t> result;
            set<uint64_t> selected(document_view.page->get_surface()->get_selection_list().begin(), document_view.page->get_surface()->get_selection_list().end());

            for(uint64_t key : document_view.page->get_surface()->get_selection_list())
            {
                if((key == document_view.document->get_root().key) || !document_view.document->contains_node(key))
                {
                    continue;
                }

                bool nested = false;
                uint64_t parent_target = document_view.document->get_parent_key(key);

                while(parent_target != 0u)
                {
                    if(selected.contains(parent_target))
                    {
                        nested = true;
                        break;
                    }

                    parent_target = document_view.document->get_parent_key(parent_target);
                }

                if(!nested)
                {
                    result.push_back(key);
                }
            }

            return result;
        }

        static u32string get_unique_name(const design_document &document, const u32string &name)
        {
            auto available = [&document](const u32string &candidate)
            {
                return !document.contains_name(candidate);
            };

            if(available(name))
            {
                return name;
            }

            uint64_t suffix = 1u;

            while(!available((name + U"_") + get_number_text(suffix)))
            {
                suffix++;
            }

            return (name + U"_") + get_number_text(suffix);
        }

        static uint64_t get_current_page_parent(const document_view_t &view, uint64_t key)
        {
            if(auto tab = dynamic_pointer_cast<tabcontrol>(view.page->get_surface()->get_preview_control(key)))
            {
                auto selected_page = tab->get_selected_page();

                for(const auto &child : view.document->get_node(key).child_list)
                {
                    if(selected_page && (child.name == selected_page->get_name()))
                    {
                        return child.key;
                    }
                }

                throw designer_error(U"designer_parent_container", "selected tab page exists");
            }

            return key;
        }

        uint64_t paste_node(design_document &document, uint64_t parent_target, const design_node_t &source, bool offset)
        {
            u32string name = get_unique_name(document, source.name);
            uint64_t key = document.add_control(parent_target, source.type, name, source.collection_name);

            for(const auto &child : source.child_list)
            {
                paste_node(document, key, child, false);
            }

            for(const auto &[property_name, property] : source.property_map.get_item_list())
            {
                design_property_value_t value = property;

                if(offset && (property_name == registry->get_property_name(source.type, designer_property_role_t::geometry)))
                {
                    auto rectangle = get<rectangle_t>(value);

                    if((rectangle.left <= (numeric_limits<uint64_t>::max() - PASTE_OFFSET)) && (rectangle.top <= (numeric_limits<uint64_t>::max() - PASTE_OFFSET)))
                    {
                        rectangle.left += PASTE_OFFSET;
                        rectangle.top += PASTE_OFFSET;
                    }

                    value = rectangle;
                }

                document.set_property(key, property_name, move(value));
            }

            if(!source.node_list.empty())
            {
                document.set_node_list(key, source.node_list);
            }

            if(!source.button_list.empty())
            {
                document.set_button_list(key, source.button_list);
            }

            if(!source.column_list.empty())
            {
                document.set_column_list(key, source.column_list);
            }

            if(!source.row_list.empty())
            {
                document.set_row_list(key, source.row_list);
            }

            return key;
        }

        void modify_selection(const u32string &command)
        {
            auto document_view = get_active_view();

            if(document_view == nullptr)
            {
                return;
            }

            if(command == U"select_all")
            {
                vector<uint64_t> key_list;

                for(const auto &child : document_view->document->get_root().child_list)
                {
                    if(child.collection_name == U"control_list")
                    {
                        key_list.push_back(child.key);
                    }
                }

                document_view->page->get_surface()->set_selection_list(move(key_list));
                refresh_inspector();
                return;
            }

            auto selected = get_top_selection(*document_view);

            if((command == U"copy") || (command == U"cut"))
            {
                clipboard_node_list.clear();

                for(uint64_t key : selected)
                {
                    clipboard_node_list.push_back(document_view->document->get_node(key));
                }
            }

            if(command == U"copy")
            {
                return;
            }

            run_transaction(*document_view, [this, document_view, selected, command]()
            {
                if(command == U"paste")
                {
                    uint64_t parent_target = document_view->document->get_root().key;
                    const auto &selection = document_view->page->get_surface()->get_selection_list();

                    if(!selection.empty())
                    {
                        auto item = document_view->page->get_surface()->get_preview_control(selection.front());

                        if(dynamic_cast<container_control *>(item.get()) != nullptr)
                        {
                            parent_target = selection.front();
                        }
                        else
                        {
                            parent_target = document_view->document->get_parent_key(selection.front());
                        }
                    }

                    vector<uint64_t> pasted;

                    for(const auto &node : clipboard_node_list)
                    {
                        uint64_t target_key = parent_target;

                        if(node.collection_name != U"page_list")
                        {
                            target_key = get_current_page_parent(*document_view, target_key);
                        }
                        else if(document_view->document->get_node(target_key).type == U"tabpage")
                        {
                            target_key = document_view->document->get_parent_key(target_key);
                        }

                        pasted.push_back(paste_node(*document_view->document, target_key, node, true));
                    }

                    document_view->page->get_surface()->set_selection_list(move(pasted));
                }
                else if(((command == U"remove") || (command == U"delete")) || (command == U"cut"))
                {
                    for(uint64_t key : selected)
                    {
                        document_view->document->remove_node(key);
                    }

                    document_view->page->get_surface()->set_selection_list({document_view->document->get_root().key});
                }
                else
                {
                    map<uint64_t, vector<uint64_t>> group_map;

                    for(uint64_t key : selected)
                    {
                        group_map.try_emplace(document_view->document->get_parent_key(key));
                    }

                    for(auto &[parent_target, group] : group_map)
                    {
                        for(const auto &node : document_view->document->get_node(parent_target).child_list)
                        {
                            if(ranges::find(selected, node.key) != selected.end())
                            {
                                group.push_back(node.key);
                            }
                        }

                        if(command == U"send_back")
                        {
                            ranges::reverse(group);
                        }

                        size_t index = (command == U"send_back") ? 0u : document_view->document->get_node(parent_target).child_list.size();

                        for(uint64_t key : group)
                        {
                            document_view->document->move_node(key, parent_target, document_view->document->get_node(key).collection_name, index);
                        }
                    }
                }
            });
        }

        void align_selection(const u32string &command)
        {
            auto document_view = get_active_view();

            if(document_view == nullptr)
            {
                return;
            }

            auto selected = get_top_selection(*document_view);

            if(selected.size() < size_t{2u})
            {
                return;
            }

            uint64_t parent_target = document_view->document->get_parent_key(selected.front());

            for(uint64_t key : selected)
            {
                if(document_view->document->get_parent_key(key) != parent_target)
                {
                    throw designer_error(U"designer_same_parent", "get_parent_key(key) == parent");
                }
            }

            unordered_map<uint64_t, rectangle_t> rectangle_map;
            double left = numeric_limits<double>::max();
            double top = numeric_limits<double>::max();
            double right = 0.0;
            double bottom = 0.0;
            double total_width = 0.0;
            double total_height = 0.0;
            uint64_t maximum_width = 0u;
            uint64_t maximum_height = 0u;

            for(uint64_t key : selected)
            {
                auto rectangle = document_view->page->get_surface()->get_preview_control(key)->get_rect();
                rectangle_map.emplace(key, rectangle);
                left = min(left, static_cast<double>(rectangle.left));
                top = min(top, static_cast<double>(rectangle.top));
                right = max(right, static_cast<double>(rectangle.left) + static_cast<double>(rectangle.width));
                bottom = max(bottom, static_cast<double>(rectangle.top) + static_cast<double>(rectangle.height));
                total_width += static_cast<double>(rectangle.width);
                total_height += static_cast<double>(rectangle.height);
                maximum_width = max(maximum_width, rectangle.width);
                maximum_height = max(maximum_height, rectangle.height);
            }

            bool distribute = command.starts_with(U"distribute_");
            bool horizontal = command == U"distribute_horizontal";

            if(distribute)
            {
                ranges::stable_sort(selected, [&rectangle_map, horizontal](uint64_t first, uint64_t second)
                {
                    const auto &a = rectangle_map.at(first);
                    const auto &b = rectangle_map.at(second);
                    return horizontal ? (a.left < b.left) : (a.top < b.top);
                });
            }

            run_transaction(*document_view, [this, document_view, selected, rectangle_map, left, top, right, bottom, total_width, total_height, maximum_width, maximum_height, command, distribute, horizontal]()
            {
                double coordinate = horizontal ? left : top;
                double span = horizontal ? (right - left) : (bottom - top);
                double extent = horizontal ? total_width : total_height;
                double gap = (span - extent) / static_cast<double>(selected.size() - size_t{1u});

                for(size_t index = 0u;index < selected.size();index++)
                {
                    rectangle_t rectangle = rectangle_map.at(selected[index]);

                    if(distribute)
                    {
                        if(horizontal)
                        {
                            rectangle.left = get_logical_coordinate(coordinate);
                            coordinate += static_cast<double>(rectangle.width) + gap;
                        }
                        else
                        {
                            rectangle.top = get_logical_coordinate(coordinate);
                            coordinate += static_cast<double>(rectangle.height) + gap;
                        }
                    }
                    else if(command == U"align_left")
                    {
                        rectangle.left = get_logical_coordinate(left);
                    }
                    else if(command == U"align_top")
                    {
                        rectangle.top = get_logical_coordinate(top);
                    }
                    else if(command == U"align_right")
                    {
                        rectangle.left = get_logical_coordinate(right - static_cast<double>(rectangle.width));
                    }
                    else if(command == U"align_bottom")
                    {
                        rectangle.top = get_logical_coordinate(bottom - static_cast<double>(rectangle.height));
                    }
                    else if(command == U"align_horizontal")
                    {
                        rectangle.left = get_logical_coordinate((left + ((right - left) * 0.5)) - (static_cast<double>(rectangle.width) * 0.5));
                    }
                    else if(command == U"align_vertical")
                    {
                        rectangle.top = get_logical_coordinate((top + ((bottom - top) * 0.5)) - (static_cast<double>(rectangle.height) * 0.5));
                    }
                    else if(command == U"align_center")
                    {
                        rectangle.left = get_logical_coordinate((left + ((right - left) * 0.5)) - (static_cast<double>(rectangle.width) * 0.5));
                        rectangle.top = get_logical_coordinate((top + ((bottom - top) * 0.5)) - (static_cast<double>(rectangle.height) * 0.5));
                    }
                    else if(command == U"same_width")
                    {
                        rectangle.width = maximum_width;
                    }
                    else if(command == U"same_height")
                    {
                        rectangle.height = maximum_height;
                    }

                    document_view->document->set_property(selected[index], registry->get_property_name(document_view->document->get_node(selected[index]).type, designer_property_role_t::geometry), rectangle);
                }
            });
        }

        void prompt_rename()
        {
            weak_ptr<uint8_t> token = lifetime;
            auto document_view = get_active_view();

            if((document_view == nullptr) || document_view->page->get_surface()->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = document_view->page->get_surface()->get_selection_list().front();
            auto document = document_view->document;
            auto target = get_dialog_owner();

            if(!target)
            {
                return;
            }

            auto selected = inputbox(language.get_text(U"property_name"), language.get_text(U"rename"), document->get_node(key).name, 0u, target.get());

            if(token.expired())
            {
                return;
            }

            if((!selected || target->get_closed()) || (target->get_disposed() || !document->contains_node(key)))
            {
                return;
            }

            auto reason = document->get_rename_error(key, *selected);

            if(!reason.empty())
            {
                show_error_message(language.get_text(reason));
                return;
            }

            document->rename_node(key, *selected);
            refresh_all_document(document);
        }

        static design_property_value_t get_document_property_value(const design_node_t &node, const designer_property_t &property)
        {
            if(node.property_map.contains(property.name))
            {
                return node.property_map.get_value(property.name);
            }

            if((node.type == U"tabcontrol") && (property.role == designer_property_role_t::selection))
            {
                return node.child_list.empty() ? int64_t{-1} : int64_t{0};
            }

            return property.runtime_value ? (*property.runtime_value) : property.value;
        }

        design_export_result_t export_model(const design_document &document, const filesystem::path &directory, bool python)
        {
            design_export_option_t option;
            option.directory = directory;
            option.class_name = document.get_root().name;
            option.file_stem = option.class_name;
            option.create_user_file = false;
            return python ? design_exporter::export_python(document, option) : design_exporter::export_cpp(document, option);
        }

        void prepare_document(const shared_ptr<design_document> &document, function<void()> continuation, bool save_changes = true)
        {
            if(!document)
            {
                return;
            }

            if(!document->get_path().empty() && (!save_changes || !document->get_dirty()))
            {
                continuation();
                return;
            }

            prompt_file(true, false, [document, continuation = move(continuation), save_changes]()
            {
                if(!document->get_path().empty() && (!save_changes || !document->get_dirty()))
                {
                    continuation();
                }
            });
        }

        void prompt_export(bool python)
        {
            auto document = get_active_document();

            if(!document)
            {
                return;
            }

            prepare_document(document, [this, document, python]()
            {
                auto directory = document->get_path().parent_path();
                error_code error;

                if(!filesystem::is_directory(directory, error))
                {
                    show_error_message(language.get_text(U"designer_save_directory_missing"));
                    return;
                }

                auto output = export_model(*document, directory, python);
                auto target = get_dialog_owner();

                auto first_source = ranges::find_if(output.written_file_list, [python](const auto &path)
                {
                    return path.extension() == (python ? L".py" : L".h");
                });

                if(target && (first_source != output.written_file_list.end()))
                {
                    auto file_name = first_source->filename().u32string() + (python ? U"" : U" / .cpp");
                    messagebox((language.get_text(U"exported") + U"\n") + file_name, language.get_text(U"exported"), vector<messagebox_button_t>{{U"ok", language.get_text(U"confirm")}}, messagebox_icon_t::information, U"ok", target.get());
                }
            },
            false);
        }

        void start_preview(const shared_ptr<design_document> &document)
        {
            auto found = ranges::find_if(document_list, [&document](const document_view_t &document_view)
            {
                return document_view.document == document;
            });

            if(found == document_list.end())
            {
                return;
            }

            stop_preview(*found);
            auto preview = found->page->get_surface()->create_preview_window(&found->runtime_control_map);
            found->preview = preview;
            weak_ptr<uint8_t> token = lifetime;

            found->preview_close_subscription = preview->on_closed.add([this, token, preview_id = preview->get_id()](control_base &, event_args_t &)
            {
                if(!token.expired())
                {
                    defer([this, preview_id]()
                    {
                        auto view = ranges::find_if(document_list, [preview_id](const document_view_t &entry)
                        {
                            return entry.preview && (entry.preview->get_id() == preview_id);
                        });

                        if(view != document_list.end())
                        {
                            bool active = get_active_view() == &(*view);
                            stop_preview(*view);

                            if(active)
                            {
                                refresh_inspector();
                            }
                        }
                    });
                }
            });

            try
            {
                preview->show();
            }
            catch(...)
            {
                stop_preview(*found);
                refresh_preview_command();
                throw;
            }

            refresh_inspector();
        }

        void toggle_preview()
        {
            auto document_view = get_active_view();

            if(document_view == nullptr)
            {
                return;
            }

            if(document_view->preview && !document_view->preview->get_closed())
            {
                stop_preview(*document_view);
                refresh_inspector();
                return;
            }

            auto document = document_view->document;

            if(!document->get_path().empty() && !document->get_dirty())
            {
                start_preview(document);
                return;
            }

            auto target = get_dialog_owner();

            if(!target)
            {
                return;
            }

            auto result = messagebox(language.get_text(U"save_before_start"), language.get_text(U"unsaved"), vector<messagebox_button_t>{{U"save", language.get_text(U"save_and_start")}, {U"cancel", language.get_text(U"cancel")}}, messagebox_icon_t::question, U"save", target.get());

            if(((result == U"save") && !target->get_closed()) && (!target->get_disposed() && (get_active_document() == document)))
            {
                prepare_document(document, [this, document]()
                {
                    start_preview(document);
                });
            }
        }

        void request_exit()
        {
            close_requested = true;

            if(document_list.empty())
            {
                force_close = true;
                owner.close();
                return;
            }

            owner.tabcontrol_document->set_selected_index(static_cast<int64_t>(document_list.size()) - int64_t{1});
            request_close_document();
        }

        static void detach_surface(document_view_t &view)
        {
            auto surface = view.page->get_surface();
            surface->command_handler = {};
            surface->on_selection_changed.clear();
            surface->on_design_changed.clear();
            surface->on_error.clear();
            surface->on_key_down.clear();
        }

        void remove_document(const shared_ptr<design_document> &document)
        {
            auto iterator = ranges::find_if(document_list, [&document](const document_view_t &document_view)
            {
                return document_view.document == document;
            });

            if(iterator == document_list.end())
            {
                return;
            }

            refreshing = true;
            auto page = iterator->page;
            stop_preview(*iterator);
            detach_surface(*iterator);
            document_list.erase(iterator);
            owner.tabcontrol_document->get_page_list().remove(*page);
            refreshing = false;
            refresh_inspector();
            update_file_monitor(true);

            if(close_requested)
            {
                defer([this]()
                {
                    request_exit();
                });
            }
            else
            {
                defer([this]()
                {
                    present_pending_file_change();
                });
            }
        }

        void add_page()
        {
            auto document_view = get_active_view();

            if((document_view == nullptr) || document_view->page->get_surface()->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = document_view->page->get_surface()->get_selection_list().front();
            const auto &node = document_view->document->get_node(key);

            if(registry->get_registration(node.type).node_type != designer_node_type_t::page_container)
            {
                return;
            }

            run_transaction(*document_view, [this, document_view, key]()
            {
                auto container = dynamic_pointer_cast<container_control>(document_view->page->get_surface()->get_preview_control(key));
                const auto &collection_name = registry->get_registration(container->get_type()).collection_name;
                const auto &child_type = registry->get_registration(document_view->document->get_node(key).type).default_child_type;
                u32string name = get_unique_name(*document_view->document, U"page");
                uint64_t child = document_view->document->add_control(key, child_type, name, collection_name, name);
                document_view->page->get_surface()->set_selection_list({child});
            });
        }

        void apply_collection(design_document &document, uint64_t key, const u32string &mode, const vector<vector<grid_value_t>> &row_list, const vector<grid_column_t> &initial_column_list = {})
        {
            document.begin_transaction();

            try
            {
                if(mode == U"item_list")
                {
                    vector<u32string> text_list;

                    for(const auto &row : row_list)
                    {
                        text_list.push_back(grid::get_value_text(row.at(0u)));
                    }

                    const auto &node = document.get_node(key);
                    const auto &defaults = registry->get_default_property_map(node.type);
                    const auto &stored = node.property_map;
                    const auto &previous = (stored.contains(U"item_list") ? stored : defaults).get_property<vector<u32string>>(U"item_list");

                    if(previous != text_list)
                    {
                        const auto &selection_name = registry->get_property_name(node.type, designer_property_role_t::selection);
                        auto index = (stored.contains(selection_name) ? stored : defaults).get_property<int64_t>(selection_name);
                        int64_t next = -1;

                        if((index >= 0) && (static_cast<size_t>(index) < previous.size()))
                        {
                            const auto &selected_item = previous[static_cast<size_t>(index)];
                            auto occurrence = count(previous.begin(), previous.begin() + static_cast<ptrdiff_t>(index), selected_item);

                            for(size_t offset = 0u;offset < text_list.size();offset++)
                            {
                                if((text_list[offset] == selected_item) && (occurrence-- == 0))
                                {
                                    next = static_cast<int64_t>(offset);
                                    break;
                                }
                            }
                        }

                        document.set_property(key, U"item_list", text_list);
                        document.set_property(key, selection_name, next);
                    }
                }
                else if(mode == U"row_list")
                {
                    if(document.get_node(key).column_list.empty() && !initial_column_list.empty())
                    {
                        document.set_column_list(key, initial_column_list);
                    }

                    auto value = row_list;

                    if((registry->get_registration(document.get_node(key).type).content_type == designer_content_type_t::table) && registry->get_registration(document.get_node(key).type).text_cell_only)
                    {
                        for(auto &row : value)
                        {
                            for(auto &cell : row)
                            {
                                cell = grid::get_value_text(cell);
                            }
                        }
                    }

                    document.set_row_list(key, move(value));
                }
                else if(mode == U"column_list")
                {
                    const auto previous_column_list = document.get_node(key).column_list;
                    const auto previous_row_list = document.get_node(key).row_list;
                    vector<grid_column_t> column_list;
                    vector<optional<size_t>> source_index_list;
                    set<size_t> used_source_set;

                    for(const auto &row : row_list)
                    {
                        string encoded_width = form_designer_support::convert_u32str_to_str(grid::get_value_text(row.at(1u)));

                        if(encoded_width.empty())
                        {
                            throw designer_error(U"designer_column_width", "width is a nonempty positive integer");
                        }

                        uint64_t width = 0u;
                        auto parsed_width = from_chars(encoded_width.data(), encoded_width.data() + encoded_width.size(), width);

                        if((parsed_width.ec != errc{}) || (parsed_width.ptr != (encoded_width.data() + encoded_width.size())))
                        {
                            throw designer_error(U"designer_column_width", "width is a positive integer");
                        }

                        if((width == 0u) || (width > static_cast<uint64_t>(numeric_limits<int64_t>::max())))
                        {
                            throw designer_error(U"designer_column_width", "width is positive and representable");
                        }

                        optional<size_t> source_index;

                        if(row.size() > size_t{2u})
                        {
                            string encoded_index = form_designer_support::convert_u32str_to_str(grid::get_value_text(row[2u]));

                            if(!encoded_index.empty())
                            {
                                size_t index = 0u;
                                auto parsed_index = from_chars(encoded_index.data(), encoded_index.data() + encoded_index.size(), index);

                                if(((parsed_index.ec != errc{}) || (parsed_index.ptr != (encoded_index.data() + encoded_index.size()))) || ((index >= previous_column_list.size()) || !used_source_set.insert(index).second))
                                {
                                    throw designer_error(U"designer_collection", "column identity is valid and unique");
                                }

                                source_index = index;
                            }
                        }

                        bool editable = source_index ? previous_column_list[*source_index].editable : ((registry->get_registration(document.get_node(key).type).content_type == designer_content_type_t::table) && !registry->get_registration(document.get_node(key).type).text_cell_only);
                        column_list.push_back(grid_column_t{grid::get_value_text(row.at(0u)), width, editable});
                        source_index_list.push_back(source_index);
                    }

                    vector<vector<grid_value_t>> mapped_row_list;

                    for(const auto &row : previous_row_list)
                    {
                        vector<grid_value_t> mapped;

                        for(const auto &index : source_index_list)
                        {
                            mapped.push_back((index && ((*index) < row.size())) ? row[*index] : grid_value_t{u32string{}});
                        }

                        mapped_row_list.push_back(move(mapped));
                    }

                    document.set_column_list(key, move(column_list));
                    document.set_row_list(key, move(mapped_row_list));
                }

                auto probe_document = make_shared<design_document>();
                probe_document->load_json_text(document.get_json_text());
                auto probe = make_shared<design_surface>(U"control_design_surface_collection_validation");
                probe->set_document(probe_document, registry);
                document.commit_transaction();
            }
            catch(...)
            {
                document.rollback_transaction();
                throw;
            }
        }

        void apply_tabpage_collection(design_document &document, uint64_t key, const vector<vector<grid_value_t>> &row_list)
        {
            struct page_change_t
            {
                uint64_t key = 0u;
                u32string name;
                u32string text;
            };

            auto container = dynamic_pointer_cast<container_control>(registry->create_control(document.get_node(key).type, U"collection_descriptor", true));
            const auto &collection_name = registry->get_registration(container->get_type()).collection_name;
            const auto &child_type = registry->get_registration(document.get_node(key).type).default_child_type;
            vector<page_change_t> page_list;
            set<uint64_t> original_key_set;
            vector<uint64_t> original_key_list;

            for(const auto &child : document.get_node(key).child_list)
            {
                if(child.collection_name == collection_name)
                {
                    original_key_set.insert(child.key);
                    original_key_list.push_back(child.key);
                }
            }

            set<u32string> name_set;
            set<uint64_t> retained_key_set;

            for(const auto &row : row_list)
            {
                if(row.size() < size_t{2u})
                {
                    throw designer_error(U"designer_collection", "row.size() >= 2u");
                }

                page_change_t page;
                page.name = grid::get_value_text(row[0u]);
                page.text = grid::get_value_text(row[1u]);

                if(page.name.empty() || !name_set.insert(page.name).second)
                {
                    throw designer_error(U"designer_duplicate_name", "!page.name.empty() && name_set.insert(page.name).second");
                }

                if(row.size() > size_t{2u})
                {
                    string encoded = form_designer_support::convert_u32str_to_str(grid::get_value_text(row[2u]));

                    if(!encoded.empty())
                    {
                        auto parsed = from_chars(encoded.data(), encoded.data() + encoded.size(), page.key);

                        if(((parsed.ec != errc{}) || (parsed.ptr != (encoded.data() + encoded.size()))) || (!original_key_set.contains(page.key) || !retained_key_set.insert(page.key).second))
                        {
                            throw designer_error(U"designer_collection", "page key identifies one existing tab page");
                        }
                    }
                }

                page_list.push_back(move(page));
            }

            uint64_t selected_key = 0u;
            const auto &tab_node = document.get_node(key);
            auto selection_name = registry->get_property_name(tab_node.type, designer_property_role_t::selection);
            int64_t selected = tab_node.property_map.contains(selection_name) ? tab_node.property_map.get_property<int64_t>(selection_name) : int64_t{0};

            if((selected >= 0) && (static_cast<size_t>(selected) < original_key_list.size()))
            {
                selected_key = original_key_list[static_cast<size_t>(selected)];
            }

            set<u32string> reserved_name_set = name_set;
            vector<const design_node_t *> pending{&document.get_root()};

            while(!pending.empty())
            {
                auto node = pending.back();
                pending.pop_back();

                if(name_set.contains(node->name) && !original_key_set.contains(node->key))
                {
                    throw designer_error(U"designer_duplicate_name", "page name is unique in the form");
                }

                reserved_name_set.insert(node->name);

                for(const auto &child : node->child_list)
                {
                    pending.push_back(&child);
                }
            }

            document.begin_transaction();

            try
            {
                for(uint64_t old_key : original_key_list)
                {
                    if(!retained_key_set.contains(old_key))
                    {
                        document.remove_node(old_key);
                    }
                }

                for(const auto &page : page_list)
                {
                    if(page.key != 0u)
                    {
                        u32string temporary = U"__tabpage_" + get_number_text(page.key);

                        while(!reserved_name_set.insert(temporary).second)
                        {
                            temporary += U"_";
                        }

                        document.rename_node(page.key, temporary);
                    }
                }

                int64_t selected_index = -1;

                for(size_t index = 0u;index < page_list.size();index++)
                {
                    auto &page = page_list[index];

                    if(page.key == 0u)
                    {
                        page.key = document.add_control(key, child_type, page.name, collection_name, page.text);
                    }
                    else
                    {
                        document.rename_node(page.key, page.name);
                        const auto &page_property = document.get_node(page.key).property_map;
                        auto previous_text = page_property.contains(U"text") ? page_property.get_property<u32string>(U"text") : u32string{};

                        if(previous_text != page.text)
                        {
                            document.set_page_text(page.key, page.text);
                        }
                    }

                    document.move_node(page.key, key, collection_name, index);

                    if(page.key == selected_key)
                    {
                        selected_index = static_cast<int64_t>(index);
                    }
                }

                if(selected_index != selected)
                {
                    document.set_property(key, selection_name, selected_index);
                }

                document.commit_transaction();
            }
            catch(...)
            {
                document.rollback_transaction();
                throw;
            }
        }

        void edit_tabpage_collection()
        {
            auto document_view = get_active_view();

            if((document_view == nullptr) || (document_view->page->get_surface()->get_selection_list().size() != size_t{1u}))
            {
                return;
            }

            uint64_t key = document_view->page->get_surface()->get_selection_list().front();
            const auto &node = document_view->document->get_node(key);

            if(registry->get_registration(node.type).node_type != designer_node_type_t::page_container)
            {
                return;
            }

            auto container = dynamic_pointer_cast<container_control>(document_view->page->get_surface()->get_preview_control(key));
            const auto &collection_name = registry->get_registration(container->get_type()).collection_name;
            vector<vector<grid_value_t>> row_list;

            for(const auto &page : node.child_list)
            {
                if(page.collection_name == collection_name)
                {
                    row_list.push_back({page.name, page.property_map.contains(U"text") ? page.property_map.get_property<u32string>(U"text") : u32string{}, get_number_text(page.key)});
                }
            }

            auto document = document_view->document;
            auto dialog_window = make_shared<designer_table_dialog>(U"designer_tabpage_collection");
            dialog_window->set_title(language.get_text(U"edit_collection"));

            dialog_window->set_source({{language.get_text(U"property_name"), 400u, true}, {language.get_text(U"text"), 460u, true}}, move(row_list), [this, document, key](const vector<vector<grid_value_t>> &row, u32string &error)
            {
                try
                {
                    apply_tabpage_collection(*document, key, row);

                    defer([this, document]()
                    {
                        refresh_all_document(document);
                    });

                    return true;
                }
                catch(const exception &failure)
                {
                    error = language.get_error_text(failure);
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void edit_toolbar()
        {
            auto document_view = get_active_view();

            if((document_view == nullptr) || (document_view->page->get_surface()->get_selection_list().size() != size_t{1u}))
            {
                return;
            }

            uint64_t key = document_view->page->get_surface()->get_selection_list().front();
            const auto &node = document_view->document->get_node(key);

            if(registry->get_registration(node.type).content_type != designer_content_type_t::toolbar)
            {
                return;
            }

            auto document = document_view->document;
            auto dialog_window = make_shared<designer_toolbar_dialog>(U"designer_toolbar");

            dialog_window->set_source(node.button_list, [this, document, key](designer_toolbar_dialog &source_dialog, u32string &error)
            {
                document->begin_transaction();

                try
                {
                    document->set_button_list(key, source_dialog.get_button_list());
                    auto validation_document = make_shared<design_document>();
                    validation_document->load_json_text(document->get_json_text());
                    auto validation_surface = make_shared<design_surface>(U"control_design_surface_toolbar_validation");
                    validation_surface->set_document(validation_document, registry);
                    document->commit_transaction();

                    defer([this, document]()
                    {
                        refresh_all_document(document);
                    });

                    return true;
                }
                catch(const exception &failure)
                {
                    document->rollback_transaction();
                    error = language.get_error_text(failure);
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void edit_menu()
        {
            auto document_view = get_active_view();

            if(document_view == nullptr)
            {
                return;
            }

            auto document = document_view->document;
            uint64_t key = document->get_root().key;
            auto dialog_window = make_shared<designer_menu_dialog>(U"designer_menu");

            dialog_window->set_source(document->get_root(), [this, document, key](designer_menu_dialog &source_dialog, u32string &error)
            {
                try
                {
                    source_dialog.apply_to_document(*document, key);

                    defer([this, document]()
                    {
                        refresh_all_document(document);
                    });

                    return true;
                }
                catch(const exception &failure)
                {
                    error = language.get_error_text(failure);
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void edit_tree_collection()
        {
            auto document_view = get_active_view();

            if((document_view == nullptr) || (document_view->page->get_surface()->get_selection_list().size() != size_t{1u}))
            {
                return;
            }

            uint64_t key = document_view->page->get_surface()->get_selection_list().front();
            const auto &node = document_view->document->get_node(key);

            if(registry->get_registration(node.type).content_type != designer_content_type_t::tree)
            {
                return;
            }

            auto document = document_view->document;
            auto dialog_window = make_shared<designer_tree_dialog>(U"designer_tree_collection");

            dialog_window->set_source(node.node_list, [this, document, key](designer_tree_dialog &source_dialog, u32string &error)
            {
                try
                {
                    document->set_node_list(key, source_dialog.get_node_list());

                    defer([this, document]()
                    {
                        refresh_all_document(document);
                    });

                    return true;
                }
                catch(const exception &failure)
                {
                    error = language.get_error_text(failure);
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void edit_collection(bool menu_edit)
        {
            if(menu_edit)
            {
                edit_menu();
                return;
            }

            auto document_view = get_active_view();

            if((document_view == nullptr) || document_view->page->get_surface()->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = document_view->page->get_surface()->get_selection_list().front();
            const auto &node = document_view->document->get_node(key);

            if(registry->get_registration(node.type).content_type == designer_content_type_t::tree)
            {
                edit_tree_collection();
                return;
            }

            vector<grid_column_t> column_list;
            vector<vector<grid_value_t>> row_list;
            u32string mode;
            auto actual = document_view->page->get_surface()->get_preview_control(key);
            auto property_map = registry->get_property_map(*actual);

            if(property_map.contains(U"item_list"))
            {
                mode = U"item_list";
                column_list = {grid_column_t{language.get_text(U"text"), 860u, true}};

                for(const auto &text : property_map.get_property<vector<u32string>>(U"item_list"))
                {
                    row_list.push_back({text});
                }
            }
            else if(registry->get_registration(node.type).content_type == designer_content_type_t::table)
            {
                mode = U"column_list";
                column_list = {grid_column_t{language.get_text(U"text"), 600u, true}, grid_column_t{language.get_text(U"property_width"), 240u, true}};

                for(size_t index = 0u;index < node.column_list.size();index++)
                {
                    const auto &column = node.column_list[index];
                    row_list.push_back({column.text, static_cast<int64_t>(column.width), get_number_text(static_cast<uint64_t>(index))});
                }
            }
            else
            {
                return;
            }

            auto document = document_view->document;
            auto dialog_window = make_shared<designer_table_dialog>(U"designer_collection");
            dialog_window->set_title(language.get_text(U"edit_collection"));

            dialog_window->set_source(move(column_list), move(row_list), [this, document, key, mode](const vector<vector<grid_value_t>> &row, u32string &error)
            {
                try
                {
                    apply_collection(*document, key, mode, row);

                    defer([this, document]()
                    {
                        refresh_all_document(document);
                    });

                    return true;
                }
                catch(const exception &failure)
                {
                    error = language.get_error_text(failure);
                    return false;
                }
            });

            if(mode == U"column_list")
            {
                dialog_window->set_positive_integer_column_list({1u});
            }

            show_dialog(dialog_window);
        }

        void edit_rich_text_list()
        {
            auto view = get_active_view();

            if(!view || get_is_preview_running())
            {
                return;
            }

            auto surface = view->page->get_surface();
            const auto &selection = surface->get_selection_list();

            if(selection.size() != 1u)
            {
                return;
            }

            uint64_t key = selection.front();
            auto item = dynamic_pointer_cast<rich_label>(surface->get_preview_control(key));

            if(!item)
            {
                return;
            }

            auto document = view->document;
            auto editor = make_shared<rich_text_dialog>(item->get_rich_text_list(), item->get_foreground_color());
            show_dialog(editor);

            if(((editor->get_dialog_result() == dialog_result_t::ok) && (get_active_document() == document)) && (surface->get_selection_list() == vector<uint64_t>{key}))
            {
                u32string error;

                if(!set_selected_property(U"rich_text_list", editor->get_rich_text_list(), error, {}))
                {
                    show_error_message(error);
                }
            }
        }

        void edit_row_collection()
        {
            auto document_view = get_active_view();

            if((document_view == nullptr) || document_view->page->get_surface()->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = document_view->page->get_surface()->get_selection_list().front();
            const auto &node = document_view->document->get_node(key);
            const auto &registration = registry->get_registration(node.type);

            if(registration.content_type != designer_content_type_t::table)
            {
                return;
            }

            auto column_list = node.column_list;
            vector<grid_column_t> initial_column_list;

            if(column_list.empty())
            {
                initial_column_list.push_back(grid_column_t{U"column_1", grid_column_t::DEFAULT_WIDTH, !registration.text_cell_only});
                column_list = initial_column_list;
            }

            for(auto &column : column_list)
            {
                column.editable = true;
            }

            auto row_list = node.row_list;

            for(auto &row : row_list)
            {
                row.resize(column_list.size(), grid_value_t{u32string{}});
            }

            auto document = document_view->document;
            auto dialog_window = make_shared<designer_table_dialog>(U"designer_row_collection");
            dialog_window->set_title(language.get_text(U"edit_row_list"));

            dialog_window->set_source(move(column_list), move(row_list), [this, document, key, initial_column_list](const vector<vector<grid_value_t>> &row, u32string &error)
            {
                try
                {
                    apply_collection(*document, key, U"row_list", row, initial_column_list);

                    defer([this, document]()
                    {
                        refresh_all_document(document);
                    });

                    return true;
                }
                catch(const exception &failure)
                {
                    error = language.get_error_text(failure);
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        static bool needs_close_confirmation(design_document &document)
        {
            if(!document.get_path().empty())
            {
                error_code error;
                bool present = filesystem::is_regular_file(document.get_path(), error);

                if(!error || (error == errc::no_such_file_or_directory))
                {
                    document.set_disk_missing(!present);
                }
            }

            return document.get_dirty();
        }

        void close_document_page(uint64_t page_id)
        {
            auto found = ranges::find_if(document_list, [page_id](const document_view_t &document_view)
            {
                return document_view.page->get_id() == page_id;
            });

            if(found == document_list.end())
            {
                return;
            }

            if(found->save_pending)
            {
                found->close_after_save = true;
                return;
            }

            auto document = found->document;

            if(!needs_close_confirmation(*document))
            {
                remove_document(document);
                return;
            }

            owner.tabcontrol_document->set_selected_index(static_cast<int64_t>(distance(document_list.begin(), found)));
            request_close_document();
        }

        void bind_toolbar_command(toolbar_button &button, const u32string &command)
        {
            button.set_tooltip_text(language.get_text(command));

            button.on_click += [this, command](control_base &, event_args_t &)
            {
                execute_command(command);
            };

            command_button_map.emplace(command, &button);
        }

        void select_outline_node(tree_node *node, bool extend)
        {
            auto view = get_active_view();

            if(refreshing || !view)
            {
                return;
            }

            auto surface = view->page->get_surface();

            if(!node)
            {
                surface->set_selection_list({});
                return;
            }

            uint64_t key = stoull(form_designer_support::convert_u32str_to_str(node->get_tag()));
            surface->reveal_node(key);
            auto selection = extend ? surface->get_selection_list() : vector<uint64_t>{};

            if(extend && (key != view->document->get_root().key))
            {
                erase(selection, view->document->get_root().key);
            }

            if(erase(selection, key) == 0u)
            {
                selection.push_back(key);
            }

            surface->set_selection_list(move(selection));
        }

        void create_interface()
        {
            create_menu();
            grid_property = make_shared<propertygrid>(U"propertygrid_property");
            grid_property->set_rect(owner.blank_grid_property->get_rect());
            auto &property_parent = *static_cast<container_control *>(owner.blank_grid_property->get_parent());
            size_t property_index = property_parent.get_control_list().get_index(*owner.blank_grid_property);
            auto property_slot = property_parent.get_control_list().remove(*owner.blank_grid_property);
            property_slot->dispose();
            property_parent.get_control_list().insert(property_index, grid_property);

            auto outline = make_shared<outline_tree>(owner.treeview_object->get_name(), [this, token = weak_ptr<uint8_t>(lifetime)](tree_node *node, bool extend)
            {
                if(!token.expired())
                {
                    select_outline_node(node, extend);
                }
            });

            registry->apply_property_map(*outline, registry->get_property_map(*owner.treeview_object));
            auto &outline_parent = *static_cast<container_control *>(owner.treeview_object->get_parent());
            size_t outline_index = outline_parent.get_control_list().get_index(*owner.treeview_object);
            auto outline_slot = outline_parent.get_control_list().remove(*owner.treeview_object);
            outline_slot->dispose();
            outline_parent.get_control_list().insert(outline_index, outline);
            owner.treeview_object = outline;
            initial_window_rectangle = owner.get_rect();
            initial_workspace_rectangle = owner.splitter_workspace->get_rect();
            initial_toolbar_rectangle = owner.toolbar_command->get_rect();
            toolbox_width = owner.splitter_navigation->get_rect().width;
            inspector_width = grid_property->get_rect().width;
            owner.label_toolbox->set_text(language.get_text(U"toolbox"));
            owner.label_object_tree->set_text(language.get_text(U"object_tree"));
            bind_toolbar_command(*owner.toolbar_button_new_file, U"new_file");
            bind_toolbar_command(*owner.toolbar_button_open_file, U"open_file");
            bind_toolbar_command(*owner.toolbar_button_save_file, U"save_file");
            bind_toolbar_command(*owner.toolbar_button_undo, U"undo");
            bind_toolbar_command(*owner.toolbar_button_redo, U"redo");
            bind_toolbar_command(*owner.toolbar_button_cut, U"cut");
            bind_toolbar_command(*owner.toolbar_button_copy, U"copy");
            bind_toolbar_command(*owner.toolbar_button_paste, U"paste");
            bind_toolbar_command(*owner.toolbar_button_zoom_out, U"zoom_out");
            bind_toolbar_command(*owner.toolbar_button_zoom_reset, U"zoom_reset");
            bind_toolbar_command(*owner.toolbar_button_zoom_in, U"zoom_in");
            bind_toolbar_command(*owner.toolbar_button_run_preview, U"run_preview");
            tool_type_list.clear();
            toolbox_button_list.clear();
            uint64_t tool_button_top = 0u;

            for(const auto &type : registry->get_toolbox_type_list())
            {
                auto tool_button = make_shared<designer_toolbox_button>(U"button_tool_" + type, registry->get_registration(type).toolbox_renderer);
                tool_button->set_text(type);
                tool_button->set_rect(rectangle_t{0u, tool_button_top, owner.scrollpanel_toolbox->get_rect().width - TOOLBOX_SCROLLBAR_GUTTER, TOOL_BUTTON_HEIGHT});

                tool_button->overlay_handler = [this, type](render_context &context)
                {
                    if(toolbox_drag_type == type)
                    {
                        render_toolbox_drag(context);
                    }
                };

                tool_button->on_pointer_down += [this, type](control_base &, pointer_event_args_t &event)
                {
                    if(toolbox_drag_active)
                    {
                        return;
                    }

                    auto surface = get_active_surface();

                    if(!surface)
                    {
                        return;
                    }

                    toolbox_drag_preview = surface->create_control_preview(type);
                    toolbox_drag_surface = surface;
                    toolbox_drag_active = true;
                    toolbox_drag_type = type;
                    toolbox_drag_hand = event.hand;
                    toolbox_drag_left = event.left;
                    toolbox_drag_top = event.top;
                    owner.invalidate();
                };

                tool_button->on_pointer_move += [this](control_base &, pointer_event_args_t &event)
                {
                    auto hand = event.hand;

                    if((toolbox_drag_active && (hand == toolbox_drag_hand)) && event.has_position)
                    {
                        toolbox_drag_left = event.left;
                        toolbox_drag_top = event.top;
                        owner.invalidate();
                    }
                };

                tool_button->on_pointer_up += [this](control_base &, pointer_event_args_t &event)
                {
                    auto hand = event.hand;

                    if(!toolbox_drag_active || (hand != toolbox_drag_hand))
                    {
                        return;
                    }

                    if(event.has_position && event.has_position)
                    {
                        toolbox_drag_left = event.left;
                        toolbox_drag_top = event.top;
                    }

                    render_rectangle_t placement;
                    render_rectangle_t parent_rectangle;
                    bool valid = get_toolbox_placement(placement, parent_rectangle);
                    bool cancelled = event.cancelled;
                    auto type = toolbox_drag_type;
                    auto document_view = get_active_view();
                    double left = toolbox_drag_left;
                    double top = toolbox_drag_top;
                    toolbox_drag_active = false;
                    cancel_toolbox_drag();
                    owner.invalidate();

                    if((valid && !cancelled) && document_view)
                    {
                        auto origin = designer_render_context::get_unclipped_rectangle(*document_view->page->get_surface());

                        try
                        {
                            if(document_view->page->get_surface()->create_control_at(type, left - origin.left, top - origin.top))
                            {
                                update_surface_extent(*document_view);
                                refresh_inspector();
                            }
                        }
                        catch(const exception &error)
                        {
                            report_error(error);
                        }
                    }
                };

                tool_button->on_key_down += [this](control_base &, key_event_args_t &event)
                {
                    if(!event.key.empty() && (parse_keyboard_key(event.key) == keyboard_key_t::escape))
                    {
                        cancel_toolbox_drag();
                    }
                };

                owner.scrollpanel_toolbox->get_control_list().add(tool_button);
                toolbox_button_list.push_back(tool_button);
                tool_type_list.push_back(type);
                tool_button_top += TOOL_BUTTON_HEIGHT + TOOL_BUTTON_GAP;
            }

            weak_ptr<uint8_t> document_lifetime = lifetime;

            owner.tabcontrol_document->on_page_close += [this, document_lifetime](control_base &, tabpage_event_args_t &event)
            {
                if(!document_lifetime.expired() && event.page)
                {
                    uint64_t page_id = event.page->get_id();

                    defer([this, page_id]()
                    {
                        close_document_page(page_id);
                    });
                }
            };

            weak_ptr<uint8_t> property_lifetime = lifetime;

            grid_property->on_action_requested += [this, property_lifetime](control_base &, property_action_event_args_t &event)
            {
                if(!property_lifetime.expired() && !event.command.empty())
                {
                    auto command = event.command;

                    defer([this, command]()
                    {
                        execute_command(command);
                    });
                }
            };

            owner.treeview_object->on_selection_changed += [this](control_base &, tree_node_event_args_t &)
            {
                if(!static_cast<outline_tree &>(*owner.treeview_object).get_pointer_selection())
                {
                    select_outline_node(owner.treeview_object->get_selected_node(), false);
                }
            };

            owner.tabcontrol_document->on_selection_changed += [this](control_base &, event_args_t &)
            {
                cancel_toolbox_drag();

                if(!refreshing)
                {
                    auto document_view = get_active_view();

                    if(document_view != nullptr)
                    {
                        document_view->page->get_surface()->set_tool_type({});
                    }

                    refresh_inspector();
                    update_file_monitor(true);

                    defer([this]()
                    {
                        present_pending_file_change();
                    });
                }
            };

            activation_subscription = owner.on_activated.add([this](control_base &, event_args_t &)
            {
                owner_active = true;
                update_file_monitor(true);

                defer([this]()
                {
                    present_pending_file_change();
                });
            });

            deactivation_subscription = owner.on_deactivated.add([this](control_base &, event_args_t &)
            {
                owner_active = false;
            });

            owner.on_closing += [this](control_base &, cancel_event_args_t &event)
            {
                if(!force_close)
                {
                    event.cancel = true;

                    defer([this]()
                    {
                        request_exit();
                    });
                }
            };

            owner_close_subscription = owner.on_closed.add([this, token = weak_ptr<uint8_t>(lifetime)](control_base &, event_args_t &)
            {
                if(token.expired())
                {
                    return;
                }

                clear_runtime_subscription();
                displayed_runtime_property_list.clear();
                file_monitor.stop_monitor();

                for(auto &view : document_list)
                {
                    stop_preview(view);
                }
            });

            weak_ptr<uint8_t> layout_lifetime = lifetime;

            for(const auto &divider : {owner.splitter_workspace, owner.splitter_navigation, owner.splitter_editor})
            {
                divider->on_split_position_changed += [this, layout_lifetime](control_base &source, event_args_t &)
                {
                    if(!layout_lifetime.expired() && !updating_layout)
                    {
                        if(&source == owner.splitter_workspace.get())
                        {
                            uint64_t extent = owner.splitter_workspace->get_rect().width - SPLITTER_WIDTH;
                            toolbox_width = static_cast<uint64_t>(round(static_cast<double>(extent) * owner.splitter_workspace->get_split_position()));
                        }
                        else if(&source == owner.splitter_editor.get())
                        {
                            uint64_t extent = owner.splitter_editor->get_rect().width - SPLITTER_WIDTH;
                            uint64_t first = static_cast<uint64_t>(round(static_cast<double>(extent) * owner.splitter_editor->get_split_position()));
                            inspector_width = min(extent - first, extent - min(extent, MINIMUM_CANVAS_WIDTH));
                        }

                        update_layout();
                    }
                };
            }

            owner.on_size_changed += [this](control_base &, event_args_t &)
            {
                update_layout();
            };

            update_layout();
        }

    public:
        explicit implementation(designer_window &window) : owner(window), registry(make_shared<designer_control_registry>())
        {
            create_interface();
            owner.set_title(language.get_text(U"title"));
            refresh_inspector();
        }

        ~implementation()
        {
            cancel_toolbox_drag();
            clear_runtime_subscription();
            lifetime.reset();
            file_monitor.stop_monitor();
            owner.on_closed.remove(owner_close_subscription);
            owner.on_activated.remove(activation_subscription);
            owner.on_deactivated.remove(deactivation_subscription);
            owner.on_closing.clear();
            owner.on_size_changed.clear();
            owner.treeview_object->on_selection_changed.clear();
            owner.tabcontrol_document->on_selection_changed.clear();
            owner.tabcontrol_document->on_page_close.clear();
            grid_property->on_action_requested.clear();

            for(const auto &[command, item] : command_item_map)
            {
                item->on_click.clear();
            }

            for(const auto &[command, item] : command_button_map)
            {
                item->on_click.clear();
            }

            for(const auto &divider : {owner.splitter_workspace, owner.splitter_navigation, owner.splitter_editor})
            {
                divider->on_split_position_changed.clear();
            }

            for(const auto &button : toolbox_button_list)
            {
                button->overlay_handler = {};
                button->on_pointer_down.clear();
                button->on_pointer_move.clear();
                button->on_pointer_up.clear();
                button->on_key_down.clear();
            }

            for(auto &document_view : document_list)
            {
                stop_preview(document_view);
                detach_surface(document_view);
            }

            owner.get_control_list().clear();
            owner.set_menu(nullptr);
        }

        size_t get_document_count() const
        {
            return document_list.size();
        }

        shared_ptr<design_document> get_active_document() const
        {
            auto index = get_active_index();
            return index ? document_list[*index].document : nullptr;
        }

        shared_ptr<design_surface> get_active_surface() const
        {
            auto index = get_active_index();
            return index ? document_list[*index].page->get_surface() : nullptr;
        }

        void create_document()
        {
            add_document(make_shared<design_document>(U"form_window_" + get_number_text(next_document)));
        }

        bool open_document(const filesystem::path &path, bool user_selection = false)
        {
            if(select_open_path(path))
            {
                return true;
            }

            auto document = make_shared<design_document>();

            if(user_selection)
            {
                auto reason = document->load_for_designer(path);

                if(!reason.empty())
                {
                    show_error_message(language.get_text(reason));
                    return false;
                }
            }
            else
            {
                document->load(path);
            }

            configuration.set_last_directory(filesystem::absolute(path).parent_path());
            add_document(move(document));
            return true;
        }

        void save_document(const filesystem::path &path)
        {
            auto view = get_active_view();

            if(!view || view->save_pending)
            {
                return;
            }

            auto document = view->document;
            bool saved = false;

            if(select_open_path(path, document))
            {
                return;
            }

            if(!document->get_path().empty() && design_file::is_same_path(path, document->get_path()))
            {
                auto watch = get_file_watch(*view);
                auto snapshot = design_file::inspect_file(watch.path, {}, false);
                saved = complete_file_save(document, path, false, {move(watch), move(snapshot), {}});
            }
            else
            {
                auto snapshot = design_file::inspect_file(path, {}, false);
                saved = persist_document(document, path, false, &snapshot->fingerprint);
            }

            if(saved)
            {
                configuration.set_last_directory(filesystem::absolute(path).parent_path());
            }
        }

        void export_document(const filesystem::path &directory, bool python)
        {
            auto document = get_active_document();

            if(document)
            {
                export_model(*document, directory, python);
            }
        }

        bool set_selected_property(const u32string &name, design_property_value_t value, u32string &error, const string &field)
        {
            if(get_is_preview_running())
            {
                error = language.get_text(U"runtime_inspector_read_only");
                return false;
            }

            return write_selected_property(name, move(value), error, field);
        }

        bool write_selected_property(const u32string &name, design_property_value_t value, u32string &error, const string &field, optional<uint64_t> target = {})
        {
            auto document_view = get_active_view();

            if((document_view == nullptr) || (!target && document_view->page->get_surface()->get_selection_list().empty()))
            {
                error = language.get_text(U"designer_missing_selection");
                return false;
            }

            auto document = document_view->document;
            auto selected = target ? vector<uint64_t>{*target} : document_view->page->get_surface()->get_selection_list();

            if(document->get_transaction_active())
            {
                error = language.get_text(U"designer_transaction");
                return false;
            }

            document->begin_transaction();

            auto reject = [&](const u32string &reason)
            {
                error = language.get_text(reason);
                document->rollback_transaction();
                return false;
            };

            try
            {
                for(uint64_t key : selected)
                {
                    auto actual = document_view->page->get_surface()->get_preview_control(key);

                    if(!actual)
                    {
                        return reject(U"designer_missing_selection");
                    }

                    if(name != U"menu_enabled")
                    {
                        auto property_list = registry->get_property_list(*actual);
                        auto descriptor = ranges::find(property_list, name, &designer_property_t::name);

                        if((descriptor == property_list.end()) || descriptor->read_only)
                        {
                            return reject(U"readonly");
                        }
                    }

                    if(name == U"menu_enabled")
                    {
                        const auto &node = document->get_node(key);

                        if((registry->get_registration(node.type).node_type != designer_node_type_t::surface) || !holds_alternative<bool>(value))
                        {
                            return reject(U"designer_property_value");
                        }

                        optional<uint64_t> menu_key;

                        for(const auto &child : node.child_list)
                        {
                            if(registry->get_registration(child.type).node_type == designer_node_type_t::menu)
                            {
                                menu_key = child.key;
                                break;
                            }
                        }

                        const auto *menu_enabled = get_if<bool>(&value);

                        if(menu_enabled == nullptr)
                        {
                            return reject(U"designer_property_type");
                        }

                        if(*menu_enabled && !menu_key)
                        {
                            const auto &collection = registry->get_registration(node.type).collection_name;
                            auto menu_name = get_unique_name(*document, U"menubar_main");
                            document->add_control(key, registry->get_type_name(designer_node_type_t::menu), menu_name, collection);
                        }
                        else if(!*menu_enabled && menu_key)
                        {
                            document->set_property(*menu_key, registry->get_property_name(document->get_node(*menu_key).type, designer_property_role_t::visibility), false);
                        }
                        else if(*menu_enabled && menu_key)
                        {
                            document->set_property(*menu_key, registry->get_property_name(document->get_node(*menu_key).type, designer_property_role_t::visibility), true);
                        }
                    }
                    else if(name == registry->get_property_name(document->get_node(key).type, designer_property_role_t::identity))
                    {
                        if(selected.size() != size_t{1u})
                        {
                            return reject(U"designer_single_selection");
                        }

                        auto text = get_if<u32string>(&value);

                        if(!text)
                        {
                            return reject(U"designer_invalid_name");
                        }

                        auto reason = document->get_rename_error(key, *text);

                        if(!reason.empty())
                        {
                            return reject(reason);
                        }

                        document->rename_node(key, *text);
                    }
                    else
                    {
                        design_property_value_t updated = value;

                        if(!field.empty())
                        {
                            design_property_value_t previous;
                            const auto &node = document->get_node(key);

                            if(node.property_map.contains(name))
                            {
                                previous = node.property_map.get_value(name);
                            }
                            else
                            {
                                auto property_list = registry->get_property_list(*actual);

                                auto found = ranges::find_if(property_list, [&name](const designer_property_t &property)
                                {
                                    return property.name == name;
                                });

                                if(found == property_list.end())
                                {
                                    return reject(U"designer_property");
                                }

                                previous = get_document_property_value(node, *found);
                            }

                            nlohmann::json original = design_serialization::encode_property(previous);
                            nlohmann::json replacement = design_serialization::encode_property(value);

                            if((original.at("type") != replacement.at("type")) || (!original.at("value").contains(field) || !replacement.at("value").contains(field)))
                            {
                                return reject(U"designer_property_value");
                            }

                            original.at("value").at(field) = replacement.at("value").at(field);
                            updated = design_serialization::decode_property(original);
                        }

                        design_property_map pending;
                        pending.insert(name, updated);
                        auto reason = registry->get_property_validation_error(*actual, pending);

                        if(!reason.empty())
                        {
                            return reject(reason);
                        }

                        if(dynamic_cast<const combobox *>(actual.get()))
                        {
                            if(name == U"selected_index")
                            {
                                document->remove_property(key, U"text");
                            }
                            else if(name == U"text")
                            {
                                document->remove_property(key, U"selected_index");
                            }
                        }

                        document->set_property(key, name, move(updated));
                    }
                }

                auto probe = make_shared<design_surface>(U"control_design_surface_property_validation");
                probe->set_document(document, registry);

                for(uint64_t key : selected)
                {
                    const auto &node = document->get_node(key);
                    const auto &definition_list = registry->get_property_definition_list(node.type);
                    auto edited = ranges::find(definition_list, name, &designer_property_definition_t::name);

                    if((edited != definition_list.end()) && ((edited->range_role == designer_range_role_t::minimum) || (edited->range_role == designer_range_role_t::maximum)))
                    {
                        auto bound = ranges::find(definition_list, designer_range_role_t::value, &designer_property_definition_t::range_role);

                        if((bound != definition_list.end()) && node.property_map.contains(bound->name))
                        {
                            auto actual = probe->get_preview_control(key);
                            document->set_property(key, bound->name, bound->getter(*actual));
                        }
                    }
                }

                document->commit_transaction();

                defer([this, document]()
                {
                    refresh_all_document(document);
                });

                return true;
            }
            catch(const exception &failure)
            {
                document->rollback_transaction();
                error = language.get_error_text(failure);
                return false;
            }
        }

        void reparent_selection(uint64_t parent_target)
        {
            auto document_view = get_active_view();

            if(document_view == nullptr)
            {
                return;
            }

            parent_target = get_current_page_parent(*document_view, parent_target);
            auto container = dynamic_pointer_cast<container_control>(document_view->page->get_surface()->get_preview_control(parent_target));

            if(!container)
            {
                throw designer_error(U"designer_parent_container", "dynamic_pointer_cast<container_control>(parent) != nullptr");
            }

            auto selected = get_top_selection(*document_view);
            auto root_window = dynamic_pointer_cast<window>(container);
            auto parent_rectangle = root_window ? designer_render_context::get_client_rectangle(*root_window) : designer_render_context::get_unclipped_rectangle(*container);
            double origin_left = parent_rectangle.left;
            double origin_top = parent_rectangle.top;

            if(auto scrolling = dynamic_pointer_cast<scrollpanel>(container))
            {
                auto &child_list = scrolling->get_control_list();

                if(!child_list.is_empty())
                {
                    auto &child = child_list[0u];
                    auto child_rectangle = designer_render_context::get_unclipped_rectangle(child);
                    origin_left = child_rectangle.left - static_cast<double>(child.get_rect().left);
                    origin_top = child_rectangle.top - static_cast<double>(child.get_rect().top);
                }
            }

            unordered_map<uint64_t, rectangle_t> rectangle_map;

            for(uint64_t key : selected)
            {
                auto previous = designer_render_context::get_unclipped_rectangle(*document_view->page->get_surface()->get_preview_control(key));
                double left = previous.left - origin_left;
                double top = previous.top - origin_top;

                if((left < 0.0) || (top < 0.0))
                {
                    throw designer_error(U"designer_parent_negative_position", "left >= 0.0 && top >= 0.0");
                }

                auto local_rectangle = document_view->page->get_surface()->get_preview_control(key)->get_rect();
                local_rectangle.left = get_logical_coordinate(left);
                local_rectangle.top = get_logical_coordinate(top);
                rectangle_map.emplace(key, local_rectangle);
            }

            run_transaction(*document_view, [this, document_view, parent_target, container, selected, rectangle_map]()
            {
                for(uint64_t key : selected)
                {
                    document_view->document->move_node(key, parent_target, registry->get_registration(container->get_type()).collection_name, document_view->document->get_node(parent_target).child_list.size());
                    document_view->document->set_property(key, registry->get_property_name(document_view->document->get_node(key).type, designer_property_role_t::geometry), rectangle_map.at(key));
                }
            });
        }

        void request_close_document()
        {
            weak_ptr<uint8_t> token = lifetime;
            auto document_view = get_active_view();

            if(document_view == nullptr)
            {
                return;
            }

            if(document_view->save_pending)
            {
                document_view->close_after_save = true;
                return;
            }

            auto document = document_view->document;

            if(!needs_close_confirmation(*document))
            {
                remove_document(document);
                return;
            }

            auto target = get_dialog_owner();

            if(!target)
            {
                return;
            }

            auto result = messagebox((language.get_text(U"save_prompt") + U" : ") + document->get_root().name, language.get_text(U"unsaved"), vector<messagebox_button_t>{{U"save", language.get_text(U"save_file")}, {U"discard", language.get_text(U"discard")}, {U"cancel", language.get_text(U"cancel")}}, messagebox_icon_t::question, U"save", target.get());

            if(token.expired())
            {
                return;
            }

            if(target->get_closed() || target->get_disposed())
            {
                return;
            }

            if(result == U"discard")
            {
                remove_document(document);
            }
            else if((result == U"save") && (get_active_document() == document))
            {
                prompt_file(true, false, [this, document]()
                {
                    remove_document(document);
                });
            }
            else
            {
                close_requested = false;
            }
        }

        void execute_command(const u32string &command)
        {
            try
            {
                auto document_view = get_active_view();

                if(!document_view && (((command != U"new_file") && (command != U"open_file")) && (command != U"exit")))
                {
                    return;
                }

                if(document_view != nullptr)
                {
                    document_view->page->get_surface()->cancel_interaction();
                }

                if(command == U"new_file")
                {
                    create_document();
                }
                else if(command == U"open_file")
                {
                    prompt_file(false, false);
                }
                else if((command == U"save_file") || (command == U"save_as"))
                {
                    prompt_file(true, command == U"save_as");
                }
                else if(command == U"move_file")
                {
                    if((document_view != nullptr) && !document_view->document->get_path().empty())
                    {
                        prompt_file(true, true, {}, true);
                    }
                }
                else if(command == U"close_file")
                {
                    request_close_document();
                }
                else if(command == U"exit")
                {
                    request_exit();
                }
                else if((command == U"export_python") || (command == U"export_cpp"))
                {
                    prompt_export(command == U"export_python");
                }
                else if((command == U"undo") || (command == U"redo"))
                {
                    if(document_view != nullptr)
                    {
                        if(command == U"undo")
                        {
                            document_view->document->undo();
                        }
                        else
                        {
                            document_view->document->redo();
                        }

                        refresh_document(*document_view);
                    }
                }
                else if(((((command == U"cut") || (command == U"copy")) || ((command == U"paste") || (command == U"remove"))) || (command == U"delete")) || (((command == U"select_all") || (command == U"bring_front")) || (command == U"send_back")))
                {
                    modify_selection(command);
                }
                else if(command.starts_with(U"align_") || (command.starts_with(U"distribute_") || command.starts_with(U"same_")))
                {
                    align_selection(command);
                }
                else if(command == U"rename")
                {
                    prompt_rename();
                }
                else if(command == U"edit_toolbar")
                {
                    edit_toolbar();
                }
                else if(command == U"edit_page_list")
                {
                    edit_tabpage_collection();
                }
                else if(command == U"add_page")
                {
                    add_page();
                }
                else if((command == U"edit_collection") || (command == U"edit_menu"))
                {
                    edit_collection(command == U"edit_menu");
                }
                else if(command == U"edit_row_list")
                {
                    edit_row_collection();
                }
                else if(command == U"edit_rich_text_list")
                {
                    edit_rich_text_list();
                }
                else if(command == U"stop_preview")
                {
                    if(document_view != nullptr)
                    {
                        stop_preview(*document_view);
                        refresh_inspector();
                    }
                }
                else if(command == U"run_preview")
                {
                    toggle_preview();
                }
                else if((document_view != nullptr) && command.starts_with(U"zoom_"))
                {
                    double zoom = document_view->page->get_surface()->get_zoom();

                    if(command == U"zoom_in")
                    {
                        zoom *= ZOOM_STEP;
                    }
                    else if(command == U"zoom_out")
                    {
                        zoom /= ZOOM_STEP;
                    }
                    else
                    {
                        zoom = 1.0;
                    }

                    document_view->page->get_surface()->set_zoom(zoom);
                    update_surface_extent(*document_view);
                }
            }
            catch(const exception &error)
            {
                report_error(error);
            }
        }
};

designer_window::designer_window(const u32string &name) : designer_main_ui(name), state(make_unique<implementation>(*this))
{
}

designer_window::~designer_window() = default;

size_t designer_window::get_document_count() const
{
    return state->get_document_count();
}

shared_ptr<design_document> designer_window::get_active_document() const
{
    return state->get_active_document();
}

shared_ptr<design_surface> designer_window::get_active_surface() const
{
    return state->get_active_surface();
}

void designer_window::create_document()
{
    state->create_document();
}

void designer_window::open_document(const filesystem::path &path)
{
    state->open_document(path);
}

void designer_window::save_document(const filesystem::path &path)
{
    state->save_document(path);
}

void designer_window::export_document(const filesystem::path &directory, bool python)
{
    state->export_document(directory, python);
}

void designer_window::execute_command(const u32string &command)
{
    state->execute_command(command);
}

bool designer_window::set_selected_property(const u32string &name, design_property_value_t value, u32string &error, const string &field)
{
    return state->set_selected_property(name, move(value), error, field);
}

void designer_window::reparent_selection(uint64_t parent_key)
{
    state->reparent_selection(parent_key);
}

void designer_window::request_close_document()
{
    state->request_close_document();
}