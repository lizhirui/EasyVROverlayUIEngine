#include "designer_window.h"
#include "designer_control_registry.h"
#include "designer_configuration.h"
#include "designer_error.h"
#include "designer_language.h"
#include "designer_move_dialog.h"
#include "designer_menu_dialog.h"
#include "designer_table_dialog.h"
#include "designer_toolbar_dialog.h"
#include "designer_toolbox_button.h"
#include "designer_toolbox_icon.h"
#include "designer_render_context.h"
#include "document/design_serialization.h"
#include "export/design_exporter.h"
#include "propertygrid.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/container_control.h"
#include "easyvr/control/grid.h"
#include "easyvr/control/label.h"
#include "easyvr/control/listbox.h"
#include "easyvr/control/menubar.h"
#include "easyvr/control/menuitem.h"
#include "easyvr/control/panel.h"
#include "easyvr/control/scrollpanel.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/control/treeview.h"
#include "easyvr/control/panel.h"
#include "easyvr/control/splitter.h"
#include "easyvr/render/render_style.h"
#include "easyvr/control/toolbar.h"
#include "easyvr/control/toolbar_button.h"
#include "easyvr/render/render_context.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/internal/control_access.h"
#include "easyvr/dialog/file_open_dialog.h"
#include "easyvr/dialog/file_save_dialog.h"
#include "easyvr/dialog/inputbox.h"
#include "easyvr/dialog/messagebox.h"
#include "driver/process/application_environment.h"
#include <json.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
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
using namespace easyvr;

class designer_window::implementation
{
    private:
        struct document_view_t
        {
            shared_ptr<design_document> document;
            shared_ptr<design_surface> surface;
            shared_ptr<tabpage> page;
            shared_ptr<scrollpanel> viewport;
            shared_ptr<window> preview;
            uint64_t preview_close_subscription = 0u;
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

        static constexpr uint64_t WINDOW_WIDTH = 1800u;
        static constexpr uint64_t WINDOW_HEIGHT = 1080u;
        static constexpr uint64_t MARGIN = 28u;
        static constexpr uint64_t TOOLBOX_WIDTH = 240u;
        static constexpr uint64_t INSPECTOR_WIDTH = 420u;
        static constexpr uint64_t WORK_TOP = 160u;
        static constexpr uint64_t SPLITTER_WIDTH = 8u;
        static constexpr uint64_t PANE_HEADER_HEIGHT = 40u;
        static constexpr uint64_t MINIMUM_TOOLBOX_WIDTH = 180u;
        static constexpr uint64_t MINIMUM_CANVAS_WIDTH = 320u;
        static constexpr uint64_t MINIMUM_LEFT_PANE_HEIGHT = 140u;
        static constexpr uint64_t WORK_INSET = 8u;
        static constexpr uint64_t TOOLBAR_HEIGHT = 40u;
        static constexpr uint64_t CANVAS_PADDING = 32u;
        static constexpr uint64_t PASTE_OFFSET = 24u;
        static constexpr uint64_t DEFAULT_COLUMN_WIDTH = 160u;
        static constexpr uint64_t TOOL_BUTTON_HEIGHT = 38u;
        static constexpr uint64_t TOOL_BUTTON_GAP = 4u;
        static constexpr uint64_t TOOLBOX_SCROLLBAR_GUTTER = 20u;
        static constexpr double TOOLBAR_SPACING = 6.0;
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
        static constexpr double INITIAL_DEPTH_OFFSET = -1.0;
        designer_window &owner;
        designer_language language;
        designer_configuration configuration;
        shared_ptr<designer_control_registry> registry;
        shared_ptr<menubar> menu_main;
        shared_ptr<scrollpanel> panel_toolbox;
        shared_ptr<toolbar> toolbar_command;
        shared_ptr<treeview> treeview_object;
        shared_ptr<tabcontrol> tabcontrol_document;
        shared_ptr<propertygrid> grid_property;
        shared_ptr<splitter> splitter_workspace;
        shared_ptr<splitter> splitter_editor;
        shared_ptr<splitter> splitter_navigation;
        shared_ptr<panel> panel_toolbox_group;
        shared_ptr<panel> panel_tree_group;
        shared_ptr<label> label_toolbox;
        shared_ptr<label> label_tree;
        bool updating_layout = false;
        vector<document_view_t> document_list;
        vector<u32string> tool_type_list;
        vector<shared_ptr<designer_toolbox_button>> toolbox_button_list;
        unordered_map<u32string, uint64_t> tree_key_map;
        unordered_map<u32string, shared_ptr<menuitem>> command_item_map;
        unordered_map<u32string, shared_ptr<toolbar_button>> command_button_map;
        vector<design_node_t> clipboard_node_list;
        shared_ptr<window> active_dialog;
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

        static u32string get_number_text(uint64_t value)
        {
            return convert_str_to_u32str(to_string(value));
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

        shared_ptr<menuitem> add_menu(menu_container &parent_target, const u32string &command, const u32string &shortcut = {})
        {
            auto item = make_shared<menuitem>(command);
            item->set_text(language.get_text(command));
            item->set_shortcut(shortcut);

            item->on_click += [this, command](control_base &, event_data_t &)
            {
                execute_command(command);
            };

            parent_target.item_list.add(item);
            command_item_map.insert_or_assign(command, item);
            return item;
        }

        optional<size_t> get_active_index() const
        {
            int64_t index = tabcontrol_document->get_selected_index();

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

        void stop_preview(document_view_t &view)
        {
            auto preview = view.preview;
            view.preview.reset();

            if(preview)
            {
                preview->on_closed.remove(view.preview_close_subscription);
                view.preview_close_subscription = 0u;

                if(!preview->get_closed())
                {
                    preview->close("cancel", true);
                }
            }
        }

        tree_node_t create_tree_node(const design_node_t &node)
        {
            u32string key = get_number_text(node.key);
            tree_key_map.emplace(key, node.key);
            tree_node_t result{key, (node.name + U" : ") + node.type, {}};

            for(const auto &child : node.child_list)
            {
                result.child_list.push_back(create_tree_node(child));
            }

            return result;
        }

        void expand_tree_node(const tree_node_t &node)
        {
            treeview_object->set_node_expanded(node.name, true);

            for(const auto &child : node.child_list)
            {
                expand_tree_node(child);
            }
        }

        void update_document_title(document_view_t &view)
        {
            u32string text = view.document->get_path().empty() ? view.document->get_root().name : view.document->get_path().filename().u32string();

            if(view.document->get_dirty())
            {
                text += U" *";
            }

            tabcontrol_document->tabpage_list.set_text(*view.page, text);
        }

        void update_surface_extent(document_view_t &view)
        {
            rectangle_t root = view.surface->get_preview_control(view.document->get_root().key)->get_rect();
            double zoom = view.surface->get_zoom();
            auto parent_rectangle = view.viewport->get_rect();
            auto viewport = view.viewport->get_viewport_rectangle(render_rectangle_t{0.0, 0.0, static_cast<double>(parent_rectangle.width), static_cast<double>(parent_rectangle.height)});
            uint64_t width = max(get_canvas_dimension(root.width, zoom), static_cast<uint64_t>(viewport.width));
            uint64_t height = max(get_canvas_dimension(root.height, zoom), static_cast<uint64_t>(viewport.height));
            view.surface->set_rect(rectangle_t{0u, 0u, width, height});
        }

        void update_layout()
        {
            if(updating_layout)
            {
                return;
            }

            refresh_guard guard(updating_layout);
            uint64_t width = max(owner.get_rect().width, WINDOW_WIDTH);
            uint64_t height = max(owner.get_rect().height, WINDOW_HEIGHT);
            uint64_t work_width = width - (MARGIN * uint64_t{2u});
            uint64_t work_height = ((height - MARGIN) - WORK_TOP) - WORK_INSET;
            toolbar_command->set_rect(rectangle_t{MARGIN, WORK_TOP - TOOLBAR_HEIGHT, work_width, TOOLBAR_HEIGHT});
            splitter_workspace->set_rect(rectangle_t{MARGIN, WORK_TOP + WORK_INSET, work_width, work_height});
            uint64_t horizontal_extent = work_width - SPLITTER_WIDTH;
            uint64_t maximum_inspector_width = ((horizontal_extent - MINIMUM_TOOLBOX_WIDTH) - MINIMUM_CANVAS_WIDTH) - SPLITTER_WIDTH;
            uint64_t minimum_inspector_width = min(grid_property->get_minimum_width(work_height), maximum_inspector_width);
            double minimum_left = static_cast<double>(MINIMUM_TOOLBOX_WIDTH) / static_cast<double>(horizontal_extent);
            double maximum_left = static_cast<double>(((horizontal_extent - MINIMUM_CANVAS_WIDTH) - minimum_inspector_width) - SPLITTER_WIDTH) / static_cast<double>(horizontal_extent);
            splitter_workspace->set_split_position(clamp(splitter_workspace->get_split_position(), minimum_left, maximum_left));
            uint64_t left_width = static_cast<uint64_t>(round(static_cast<double>(horizontal_extent) * splitter_workspace->get_split_position()));
            uint64_t editor_width = horizontal_extent - left_width;
            splitter_navigation->set_rect(rectangle_t{0u, 0u, left_width, work_height});
            splitter_editor->set_rect(rectangle_t{0u, 0u, editor_width, work_height});
            uint64_t editor_extent = editor_width - SPLITTER_WIDTH;
            double minimum_center = static_cast<double>(MINIMUM_CANVAS_WIDTH) / static_cast<double>(editor_extent);
            double maximum_center = static_cast<double>(editor_extent - minimum_inspector_width) / static_cast<double>(editor_extent);
            splitter_editor->set_split_position(clamp(splitter_editor->get_split_position(), minimum_center, maximum_center));
            uint64_t center_width = static_cast<uint64_t>(round(static_cast<double>(editor_extent) * splitter_editor->get_split_position()));
            uint64_t inspector_width = editor_extent - center_width;
            tabcontrol_document->set_rect(rectangle_t{0u, 0u, center_width, work_height});
            grid_property->set_rect(rectangle_t{0u, 0u, inspector_width, work_height});
            uint64_t vertical_extent = work_height - SPLITTER_WIDTH;
            double minimum_vertical = static_cast<double>(MINIMUM_LEFT_PANE_HEIGHT) / static_cast<double>(vertical_extent);
            splitter_navigation->set_split_position(clamp(splitter_navigation->get_split_position(), minimum_vertical, 1.0 - minimum_vertical));
            uint64_t toolbox_height = static_cast<uint64_t>(round(static_cast<double>(vertical_extent) * splitter_navigation->get_split_position()));
            uint64_t tree_height = vertical_extent - toolbox_height;
            panel_toolbox_group->set_rect(rectangle_t{0u, 0u, left_width, toolbox_height});
            panel_tree_group->set_rect(rectangle_t{0u, 0u, left_width, tree_height});
            label_toolbox->set_rect(rectangle_t{0u, 0u, left_width, PANE_HEADER_HEIGHT});
            panel_toolbox->set_rect(rectangle_t{0u, PANE_HEADER_HEIGHT, left_width, toolbox_height - PANE_HEADER_HEIGHT});
            label_tree->set_rect(rectangle_t{0u, 0u, left_width, PANE_HEADER_HEIGHT});
            treeview_object->set_rect(rectangle_t{0u, PANE_HEADER_HEIGHT, left_width, tree_height - PANE_HEADER_HEIGHT});

            for(const auto &button : toolbox_button_list)
            {
                auto rectangle = button->get_rect();
                rectangle.width = left_width - TOOLBOX_SCROLLBAR_GUTTER;
                button->set_rect(rectangle);
            }

            for(auto &view : document_list)
            {
                view.viewport->set_rect(rectangle_t{0u, 0u, center_width, work_height - tabcontrol_document->get_tab_size()});
                update_surface_extent(view);
            }
        }

        void refresh_inspector()
        {
            if(refreshing)
            {
                return;
            }

            refresh_guard guard(refreshing);
            auto view = get_active_view();
            tree_key_map.clear();
            vector<designer_property_t> property_list;
            vector<uint64_t> source_id_list;

            if(view != nullptr)
            {
                update_document_title(*view);
                update_surface_extent(*view);
                tree_node_t root = create_tree_node(view->document->get_root());
                treeview_object->set_node_list({root});
                expand_tree_node(root);
                auto selected = view->surface->get_selection_list();

                for(uint64_t key : selected)
                {
                    if(auto item = view->surface->get_preview_control(key))
                    {
                        source_id_list.push_back(item->get_id());
                    }
                }

                if(!selected.empty() && view->document->contains_node(selected.front()))
                {
                    uint64_t key = selected.front();
                    treeview_object->set_selected_node(get_number_text(key));
                    const auto &node = view->document->get_node(key);
                    auto item = view->surface->get_preview_control(key);
                    property_list = registry->get_property_list(*item);

                    for(auto &property : property_list)
                    {
                        if(property.name == U"name")
                        {
                            property.value = node.name;
                            property.read_only = node.type == U"window";
                        }
                        else if(node.property_map.contains(property.name))
                        {
                            property.value = node.property_map.get_value(property.name);
                        }
                    }

                    if(node.type == U"window")
                    {
                        bool has_menu = ranges::any_of(node.child_list, [](const design_node_t &child)
                        {
                            return ((child.type == U"menubar") && (child.collection_name == U"menu")) && (!child.property_map.contains(U"visible") || child.property_map.get_property<bool>(U"visible"));
                        });

                        designer_property_t property{U"menu_enabled", has_menu, false};
                        property.choice_list[""] = {true, false};
                        property_list.push_back(move(property));
                    }

                    if(selected.size() > size_t{1u})
                    {
                        vector<unordered_map<u32string, designer_property_t>> other_property_map_list;

                        for(size_t index = 1u;index < selected.size();index++)
                        {
                            unordered_map<u32string, designer_property_t> property_map;

                            if(view->document->contains_node(selected[index]))
                            {
                                const auto &other_node = view->document->get_node(selected[index]);
                                auto other_list = registry->get_property_list(*view->surface->get_preview_control(selected[index]));

                                for(auto &property : other_list)
                                {
                                    if(other_node.property_map.contains(property.name))
                                    {
                                        property.value = other_node.property_map.get_value(property.name);
                                    }

                                    property_map.emplace(property.name, move(property));
                                }
                            }

                            other_property_map_list.push_back(move(property_map));
                        }

                        property_list.erase(remove_if(property_list.begin(), property_list.end(), [&other_property_map_list](designer_property_t &property)
                        {
                            if(property.name == U"name")
                            {
                                property.read_only = true;
                            }

                            bool mixed = false;

                            for(const auto &other_property_map : other_property_map_list)
                            {
                                auto found = other_property_map.find(property.name);

                                if((found == other_property_map.end()) || (found->second.value.index() != property.value.index()))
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
                treeview_object->set_node_list({});
            }

            grid_property->set_source(property_list, [this](const u32string &name, property_value value, const string &field, u32string &error)
            {
                return set_selected_property(name, move(value), error, field);
            },
            source_id_list);

            if(grid_property->get_rect().width < grid_property->get_minimum_width(grid_property->get_rect().height))
            {
                update_layout();
            }

            command_item_map.at(U"undo")->set_enabled((view != nullptr) && view->document->get_can_undo());
            command_item_map.at(U"redo")->set_enabled((view != nullptr) && view->document->get_can_redo());
            command_item_map.at(U"move_file")->set_enabled((view != nullptr) && !view->document->get_path().empty());
            bool can_rename = (view != nullptr) && (view->surface->get_selection_list().size() == size_t{1u});

            if(can_rename)
            {
                can_rename = view->surface->get_selection_list().front() != view->document->get_root().key;
            }

            command_item_map.at(U"rename")->set_enabled(can_rename);
            refresh_preview_command();
        }

        void show_dialog(const shared_ptr<window> &dialog_window)
        {
            if(active_dialog && !active_dialog->get_closed())
            {
                return;
            }

            active_dialog = dialog_window;
            dialog_window->set_physical_scale(owner.get_physical_scale());
            weak_ptr<window> weak_dialog = dialog_window;

            dialog_window->on_closed += [this, weak_dialog](control_base &, event_data_t &)
            {
                defer([this, weak_dialog]()
                {
                    if(active_dialog == weak_dialog.lock())
                    {
                        active_dialog.reset();
                    }
                });
            };

            dialog_window->show_dialog(owner);
        }

        void show_error_message(const u32string &message)
        {
            auto dialog_window = make_shared<messagebox>(U"designer_error");
            dialog_window->set_title(language.get_text(U"error"));
            dialog_window->set_icon(messagebox_icon_t::error);
            dialog_window->set_message(message);
            dialog_window->set_button_list({messagebox_button_t{U"ok", language.get_text(U"confirm")}});

            if(active_dialog && !active_dialog->get_closed())
            {
                dialog_window->show_dialog(*active_dialog);
            }
            else
            {
                show_dialog(dialog_window);
            }
        }

        void report_error(const exception &error)
        {
            show_error_message(convert_str_to_u32str(get_error_message(error)));
        }

        void refresh_document(document_view_t &view)
        {
            view.surface->rebuild_preview();
            refresh_inspector();
        }

        void refresh_all_document(const shared_ptr<design_document> &document)
        {
            for(auto &view : document_list)
            {
                if(view.document == document)
                {
                    if(view.preview && (view.preview->get_name() != document->get_root().name))
                    {
                        stop_preview(view);
                    }

                    refresh_document(view);
                    break;
                }
            }
        }

        void prompt_file(bool save, bool save_as, function<void()> continuation = {}, bool move_file = false)
        {
            auto view = get_active_view();

            if(save && (view == nullptr))
            {
                return;
            }

            if(((save && !save_as) && !move_file) && !view->document->get_path().empty())
            {
                view->document->save(view->document->get_path());
                refresh_all_document(view->document);

                if(continuation)
                {
                    continuation();
                }

                return;
            }

            shared_ptr<file_dialog> dialog_window;

            if(save)
            {
                shared_ptr<file_save_dialog> saver;

                if(move_file)
                {
                    auto mover = make_shared<designer_move_dialog>(U"designer_save");
                    mover->set_source_path(view->document->get_path());
                    saver = mover;
                }
                else
                {
                    saver = make_shared<file_save_dialog>(U"designer_save");
                }

                saver->set_default_extension(U"easyvrui");
                dialog_window = saver;
            }
            else
            {
                dialog_window = make_shared<file_open_dialog>(U"designer_open");
            }

            dialog_window->set_title(language.get_text(move_file ? U"move_file" : (save ? U"save_as" : U"open_file")));
            dialog_window->set_filter_list({file_filter_t{language.get_text(U"design_file_filter"), {U"*.easyvrui"}}, file_filter_t{language.get_text(U"all_file_filter"), {U"*.*"}}});

            if(move_file)
            {
                auto &button_move = dynamic_cast<button &>(dialog_window->get_control_list()[U"button_confirm"]);
                button_move.set_text(language.get_text(U"move"));
            }

            shared_ptr<design_document> document = view ? view->document : nullptr;

            if(!configuration.get_last_directory().empty())
            {
                dialog_window->set_directory(configuration.get_last_directory().u32string());
            }
            else if(document && !document->get_path().empty())
            {
                dialog_window->set_directory(document->get_path().parent_path().u32string());
            }

            if(save)
            {
                dialog_window->set_filename(document->get_path().empty() ? (document->get_root().name + U".easyvrui") : document->get_path().filename().u32string());
            }

            weak_ptr<file_dialog> weak_dialog = dialog_window;

            dialog_window->on_dialog_finished += [this, weak_dialog, document, save, move_file, continuation](control_base &, event_data_t &)
            {
                auto current = weak_dialog.lock();

                if(current)
                {
                    auto selected_path = current->get_selected_path();
                    auto directory = selected_path.empty() ? filesystem::path(current->get_directory()) : filesystem::path(selected_path).parent_path();
                    configuration.set_last_directory(directory);
                }

                if(!current || current->get_selected_path().empty())
                {
                    close_requested = false;
                    return;
                }

                filesystem::path path(current->get_selected_path());
                defer([this, path, document, save, move_file, continuation]() mutable
                {
                    try
                    {
                        if(save)
                        {
                            if(path.extension().empty())
                            {
                                path += ".easyvrui";
                            }

                            if(move_file)
                            {
                                document->move_file(path);
                            }
                            else
                            {
                                document->save(path);
                            }

                            refresh_all_document(document);
                        }
                        else
                        {
                            open_document(path);
                        }

                        if(continuation)
                        {
                            continuation();
                        }
                    }
                    catch(const exception &error)
                    {
                        close_requested = false;
                        report_error(error);
                    }
                });
            };

            show_dialog(dialog_window);
        }

        void run_transaction(document_view_t &view, const function<void()> &operation)
        {
            view.surface->cancel_interaction();
            view.document->begin_transaction();

            try
            {
                operation();
                view.surface->rebuild_preview();
                view.document->commit_transaction();
            }
            catch(...)
            {
                view.document->rollback_transaction();
                view.surface->rebuild_preview();
                throw;
            }

            refresh_inspector();
        }

        void add_toolbar_separator(const u32string &name)
        {
            auto separator = make_shared<toolbar_button>(name);
            separator->set_separator(true);
            toolbar_command->button_list.add(separator);
        }

        void add_toolbar(const u32string &command)
        {
            auto button_action = make_shared<toolbar_button>(U"button_" + command);
            button_action->set_icon(designer_toolbox_icon::create_command_image(command));
            button_action->set_tooltip_text(language.get_text(command));

            button_action->on_click += [this, command](control_base &, event_data_t &)
            {
                execute_command(command);
            };

            toolbar_command->button_list.add(button_action);
            command_button_map.emplace(command, button_action);
        }

        void cancel_toolbox_drag()
        {
            bool was_active = toolbox_drag_active;
            auto hand = toolbox_drag_hand;
            toolbox_drag_active = false;
            toolbox_drag_preview.reset();
            toolbox_drag_surface.reset();
            toolbox_drag_type.clear();
            toolbox_drag_hand.clear();

            if(was_active)
            {
                ui_runtime::get_current().release(hand, true);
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

            auto surface_clip_rectangle = scrollpanel::get_clipped_rectangle(*surface);

            if(((toolbox_drag_left < static_cast<double>(surface_clip_rectangle.left)) || (toolbox_drag_left >= static_cast<double>(surface_clip_rectangle.left + surface_clip_rectangle.width))) || ((toolbox_drag_top < static_cast<double>(surface_clip_rectangle.top)) || (toolbox_drag_top >= static_cast<double>(surface_clip_rectangle.top + surface_clip_rectangle.height))))
            {
                return false;
            }

            auto origin = scrollpanel::get_unclipped_rectangle(*surface);
            rectangle_t rectangle;
            uint64_t parent_key = 0u;

            if(!surface->get_control_placement(toolbox_drag_type, toolbox_drag_left - origin.left, toolbox_drag_top - origin.top, parent_key, rectangle))
            {
                return false;
            }

            auto parent_instance = surface->get_preview_control(parent_key);
            auto parent_bounds = scrollpanel::get_unclipped_rectangle(*parent_instance);
            auto parent_clip = scrollpanel::get_clipped_rectangle(*parent_instance);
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
            auto body = context.get_rectangle(owner);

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
                auto surface_clip_rectangle = scrollpanel::get_clipped_rectangle(*surface);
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

        void add_separator(menu_container &parent_target, const u32string &name)
        {
            auto item = make_shared<menuitem>(name);
            item->set_separator(true);
            parent_target.item_list.add(item);
        }

        void create_menu()
        {
            menu_main = make_shared<menubar>(U"menu_main");
            auto menu_file = add_menu(*menu_main, U"file");
            add_menu(*menu_file, U"new_file", U"Ctrl+N");
            add_menu(*menu_file, U"open_file", U"Ctrl+O");
            add_separator(*menu_file, U"separator_save");
            add_menu(*menu_file, U"save_file", U"Ctrl+S");
            add_menu(*menu_file, U"save_as", U"Ctrl+Shift+S");
            add_menu(*menu_file, U"move_file");
            add_menu(*menu_file, U"close_file", U"Ctrl+W");
            add_separator(*menu_file, U"separator_exit");
            add_menu(*menu_file, U"exit", U"Alt+F4");
            auto menu_edit = add_menu(*menu_main, U"edit");
            add_menu(*menu_edit, U"undo", U"Ctrl+Z");
            add_menu(*menu_edit, U"redo", U"Ctrl+Y");
            add_separator(*menu_edit, U"separator_clipboard");
            add_menu(*menu_edit, U"cut", U"Ctrl+X");
            add_menu(*menu_edit, U"copy", U"Ctrl+C");
            add_menu(*menu_edit, U"paste", U"Ctrl+V");
            add_menu(*menu_edit, U"remove", U"Delete");
            add_menu(*menu_edit, U"select_all", U"Ctrl+A");
            add_separator(*menu_edit, U"separator_rename");
            add_menu(*menu_edit, U"rename", U"F2");
            auto menu_view = add_menu(*menu_main, U"view");
            add_separator(*menu_view, U"separator_zoom");
            add_menu(*menu_view, U"zoom_in");
            add_menu(*menu_view, U"zoom_out");
            add_menu(*menu_view, U"zoom_reset", U"Ctrl+0");
            auto menu_layout = add_menu(*menu_main, U"layout_menu");
            auto menu_align = add_menu(*menu_layout, U"alignment");
            auto menu_edge = add_menu(*menu_align, U"align_edge");
            add_menu(*menu_edge, U"align_left", U"Ctrl+Alt+ArrowLeft");
            add_menu(*menu_edge, U"align_top", U"Ctrl+Alt+ArrowUp");
            add_menu(*menu_edge, U"align_right", U"Ctrl+Alt+ArrowRight");
            add_menu(*menu_edge, U"align_bottom", U"Ctrl+Alt+ArrowDown");
            auto menu_center = add_menu(*menu_align, U"align_center_menu");
            add_menu(*menu_center, U"align_center", U"Ctrl+Alt+C");
            add_menu(*menu_center, U"align_horizontal", U"Ctrl+Alt+H");
            add_menu(*menu_center, U"align_vertical", U"Ctrl+Alt+V");
            auto menu_size = add_menu(*menu_layout, U"size_menu");
            add_menu(*menu_size, U"same_width");
            add_menu(*menu_size, U"same_height");
            auto menu_spacing = add_menu(*menu_layout, U"spacing_menu");
            add_menu(*menu_spacing, U"distribute_horizontal");
            add_menu(*menu_spacing, U"distribute_vertical");
            auto menu_order = add_menu(*menu_layout, U"order_menu");
            add_menu(*menu_order, U"bring_front");
            add_menu(*menu_order, U"send_back");
            auto menu_export = add_menu(*menu_main, U"export");
            add_menu(*menu_export, U"export_python");
            add_menu(*menu_export, U"export_cpp");
            auto menu_run = add_menu(*menu_main, U"execution");
            add_menu(*menu_run, U"run_preview", U"F5");
            owner.set_menu(menu_main);
        }

        void add_document(shared_ptr<design_document> document)
        {
            u32string suffix = get_number_text(next_document++);
            document_view_t view;
            view.document = move(document);
            view.page = make_shared<tabpage>(U"page_document_" + suffix);
            view.viewport = make_shared<scrollpanel>(U"scrollpanel_design_" + suffix);
            view.viewport->set_rect(rectangle_t{0u, 0u, 900u, 800u});
            view.surface = make_shared<design_surface>(U"design_surface_" + suffix);
            view.surface->set_document(view.document, registry);
            view.surface->set_rect(rectangle_t{0u, 0u, 1200u, 1000u});

            view.surface->command_handler = [this](const u32string &command)
            {
                execute_command(command);
            };

            view.surface->on_selection_changed += [this](control_base &, event_data_t &)
            {
                defer([this]()
                {
                    refresh_inspector();
                });
            };

            view.surface->on_design_changed += [this](control_base &, event_data_t &)
            {
                defer([this]()
                {
                    refresh_inspector();
                });
            };

            view.surface->on_error += [this](control_base &, event_data_t &event)
            {
                if(event.data.contains(U"message"))
                {
                    show_error_message(event.data.get_property<u32string>(U"message"));
                }
            };

            view.viewport->get_control_list().add(view.surface);
            view.page->get_control_list().add(view.viewport);
            refreshing = true;
            document_list.push_back(view);
            tabcontrol_document->tabpage_list.add(view.page, view.document->get_root().name);
            tabcontrol_document->set_selected_index(static_cast<int64_t>(document_list.size()) - int64_t{1});
            refreshing = false;
            view.surface->set_selection_list({view.document->get_root().key});
            update_layout();
            refresh_inspector();
        }

        vector<uint64_t> get_top_selection(const document_view_t &view) const
        {
            vector<uint64_t> result;
            set<uint64_t> selected(view.surface->get_selection_list().begin(), view.surface->get_selection_list().end());

            for(uint64_t key : view.surface->get_selection_list())
            {
                if((key == view.document->get_root().key) || !view.document->contains_node(key))
                {
                    continue;
                }

                bool nested = false;
                uint64_t parent_target = view.document->get_parent_key(key);

                while(parent_target != 0u)
                {
                    if(selected.contains(parent_target))
                    {
                        nested = true;
                        break;
                    }

                    parent_target = view.document->get_parent_key(parent_target);
                }

                if(!nested)
                {
                    result.push_back(key);
                }
            }

            return result;
        }

        u32string get_unique_name(const design_document &document, uint64_t parent_target, const u32string &name, const u32string &collection) const
        {
            auto available = [&document, parent_target, &collection](const u32string &candidate)
            {
                const auto &node = document.get_node(parent_target);

                return ranges::none_of(node.child_list, [&candidate, &collection](const design_node_t &child)
                {
                    return (child.name == candidate) && (child.collection_name == collection);
                });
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

        uint64_t paste_node(design_document &document, uint64_t parent_target, const design_node_t &source, bool offset)
        {
            u32string name = get_unique_name(document, parent_target, source.name, source.collection_name);
            uint64_t key = document.add_control(parent_target, source.type, name, source.collection_name, source.collection_text);

            for(const auto &[property_name, property] : source.property_map.get_item_list())
            {
                property_value value = property;

                if(offset && (property_name == U"rect"))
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

            for(const auto &[event_name, handler_name] : source.event_handler_map)
            {
                document.set_event_handler(key, event_name, handler_name);
            }

            for(const auto &child : source.child_list)
            {
                paste_node(document, key, child, false);
            }

            return key;
        }

        void modify_selection(const u32string &command)
        {
            auto view = get_active_view();

            if(view == nullptr)
            {
                return;
            }

            if(command == U"select_all")
            {
                vector<uint64_t> key_list;

                for(const auto &child : view->document->get_root().child_list)
                {
                    if(child.collection_name == U"control_list")
                    {
                        key_list.push_back(child.key);
                    }
                }

                view->surface->set_selection_list(move(key_list));
                refresh_inspector();
                return;
            }

            auto selected = get_top_selection(*view);

            if((command == U"copy") || (command == U"cut"))
            {
                clipboard_node_list.clear();

                for(uint64_t key : selected)
                {
                    clipboard_node_list.push_back(view->document->get_node(key));
                }
            }

            if(command == U"copy")
            {
                return;
            }

            run_transaction(*view, [this, view, selected, command]()
            {
                if(command == U"paste")
                {
                    uint64_t parent_target = view->document->get_root().key;
                    const auto &selection = view->surface->get_selection_list();

                    if(!selection.empty())
                    {
                        auto item = view->surface->get_preview_control(selection.front());

                        if(dynamic_cast<container_control *>(item.get()) != nullptr)
                        {
                            parent_target = selection.front();
                        }
                        else
                        {
                            parent_target = view->document->get_parent_key(selection.front());
                        }
                    }

                    vector<uint64_t> pasted;

                    for(const auto &node : clipboard_node_list)
                    {
                        pasted.push_back(paste_node(*view->document, parent_target, node, true));
                    }

                    view->surface->set_selection_list(move(pasted));
                }
                else if(((command == U"remove") || (command == U"delete")) || (command == U"cut"))
                {
                    for(uint64_t key : selected)
                    {
                        view->document->remove_node(key);
                    }

                    view->surface->set_selection_list({view->document->get_root().key});
                }
                else
                {
                    for(uint64_t key : selected)
                    {
                        uint64_t parent_target = view->document->get_parent_key(key);
                        size_t index = (command == U"send_back") ? 0u : view->document->get_node(parent_target).child_list.size();
                        view->document->move_node(key, parent_target, view->document->get_node(key).collection_name, index);
                    }
                }
            });
        }

        void align_selection(const u32string &command)
        {
            auto view = get_active_view();

            if(view == nullptr)
            {
                return;
            }

            auto selected = get_top_selection(*view);

            if(selected.size() < size_t{2u})
            {
                return;
            }

            uint64_t parent_target = view->document->get_parent_key(selected.front());

            for(uint64_t key : selected)
            {
                if(view->document->get_parent_key(key) != parent_target)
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
                auto rectangle = view->surface->get_preview_control(key)->get_rect();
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

            run_transaction(*view, [view, selected, rectangle_map, left, top, right, bottom, total_width, total_height, maximum_width, maximum_height, command, distribute, horizontal]()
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

                    view->document->set_property(selected[index], U"rect", rectangle);
                }
            });
        }

        void prompt_rename()
        {
            auto view = get_active_view();

            if((view == nullptr) || view->surface->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = view->surface->get_selection_list().front();
            auto document = view->document;
            auto dialog_window = make_shared<inputbox>(U"designer_rename");
            dialog_window->set_title(language.get_text(U"rename"));
            dialog_window->set_prompt(language.get_text(U"property_name"));
            dialog_window->set_text(document->get_node(key).name);
            weak_ptr<inputbox> weak_dialog = dialog_window;

            dialog_window->on_dialog_finished += [this, weak_dialog, document, key](control_base &, event_data_t &)
            {
                auto current = weak_dialog.lock();

                if(current && current->get_accepted())
                {
                    u32string name = current->get_text();

                    defer([this, document, key, name]()
                    {
                        try
                        {
                            document->rename_node(key, name);
                            refresh_all_document(document);
                        }
                        catch(const exception &error)
                        {
                            report_error(error);
                        }
                    });
                }
            };

            show_dialog(dialog_window);
        }

        void export_model(const design_document &document, const filesystem::path &directory, bool python)
        {
            design_export_option_t option;
            option.directory = directory;
            option.class_name = document.get_root().name;
            option.file_stem = document.get_path().empty() ? document.get_root().name : document.get_path().stem().u32string();
            option.create_user_file = false;

            if(python)
            {
                design_exporter::export_python(document, option);
            }
            else
            {
                design_exporter::export_cpp(document, option);
            }
        }

        void prepare_document(const shared_ptr<design_document> &document, function<void()> continuation, bool save_changes = true)
        {
            if(!document || (active_dialog && !active_dialog->get_closed()))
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
                export_model(*document, document->get_path().parent_path(), python);
                auto dialog_window = make_shared<messagebox>(U"designer_export_complete");
                dialog_window->set_title(language.get_text(U"exported"));
                dialog_window->set_icon(messagebox_icon_t::information);
                auto file_name = document->get_path().stem().u32string() + (python ? U".py" : U".h / .cpp");
                dialog_window->set_message((language.get_text(U"exported") + U"\n") + file_name);
                dialog_window->set_button_list({messagebox_button_t{U"ok", language.get_text(U"confirm")}});
                show_dialog(dialog_window);
            },
            false);
        }

        void start_preview(const shared_ptr<design_document> &document)
        {
            auto found = ranges::find_if(document_list, [&document](const document_view_t &view)
            {
                return view.document == document;
            });

            if(found == document_list.end())
            {
                return;
            }

            stop_preview(*found);
            auto preview = found->surface->create_preview_window();
            found->preview = preview;
            weak_ptr<uint8_t> token = lifetime;

            found->preview_close_subscription = preview->on_closed.add([this, token](control_base &, event_data_t &)
            {
                if(!token.expired())
                {
                    defer([this]()
                    {
                        refresh_preview_command();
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

            refresh_preview_command();
        }

        void toggle_preview()
        {
            auto view = get_active_view();

            if(view == nullptr)
            {
                return;
            }

            if(view->preview && !view->preview->get_closed())
            {
                stop_preview(*view);
                refresh_preview_command();
                return;
            }

            auto document = view->document;

            if(!document->get_path().empty() && !document->get_dirty())
            {
                start_preview(document);
                return;
            }

            if(active_dialog && !active_dialog->get_closed())
            {
                return;
            }

            auto dialog_window = make_shared<messagebox>(U"designer_save_before_start");
            dialog_window->set_title(language.get_text(U"unsaved"));
            dialog_window->set_icon(messagebox_icon_t::question);
            dialog_window->set_message(language.get_text(U"save_before_start"));
            dialog_window->set_button_list({messagebox_button_t{U"save", language.get_text(U"save_and_start")}, messagebox_button_t{U"cancel", language.get_text(U"cancel")}});
            weak_ptr<messagebox> weak_dialog = dialog_window;

            dialog_window->on_dialog_finished += [this, weak_dialog, document](control_base &, event_data_t &)
            {
                auto current = weak_dialog.lock();

                if(!current || (current->get_dialog_result() != "save"))
                {
                    return;
                }

                defer([this, document, weak_dialog]()
                {
                    if(active_dialog == weak_dialog.lock())
                    {
                        active_dialog.reset();
                    }

                    if(get_active_document() == document)
                    {
                        prepare_document(document, [this, document]()
                        {
                            start_preview(document);
                        });
                    }
                });
            };

            show_dialog(dialog_window);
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

            tabcontrol_document->set_selected_index(static_cast<int64_t>(document_list.size()) - int64_t{1});
            request_close_document();
        }

        void remove_document(const shared_ptr<design_document> &document)
        {
            auto iterator = ranges::find_if(document_list, [&document](const document_view_t &view)
            {
                return view.document == document;
            });

            if(iterator == document_list.end())
            {
                return;
            }

            refreshing = true;
            auto page = iterator->page;
            stop_preview(*iterator);
            document_list.erase(iterator);
            tabcontrol_document->tabpage_list.remove(*page);
            refreshing = false;
            refresh_inspector();

            if(close_requested)
            {
                request_exit();
            }
        }

        void add_page()
        {
            auto view = get_active_view();

            if((view == nullptr) || view->surface->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = view->surface->get_selection_list().front();
            const auto &node = view->document->get_node(key);

            if(node.type != U"tabcontrol")
            {
                return;
            }

            run_transaction(*view, [this, view, key]()
            {
                u32string name = get_unique_name(*view->document, key, U"page", U"tabpage_list");
                uint64_t child = view->document->add_control(key, U"tabpage", name, U"tabpage_list", name);
                view->surface->set_selection_list({child});
            });
        }

        void append_tree_row(const vector<tree_node_t> &node_list, const u32string &parent_target, vector<vector<grid_value_t>> &row_list) const
        {
            for(const auto &node : node_list)
            {
                row_list.push_back({node.name, node.text, parent_target});
                append_tree_row(node.child_list, node.name, row_list);
            }
        }

        vector<tree_node_t> build_tree_node_list(const vector<vector<grid_value_t>> &row_list, const u32string &parent_target, set<size_t> &visited) const
        {
            vector<tree_node_t> result;

            for(size_t index = 0u;index < row_list.size();index++)
            {
                const auto &row = row_list[index];

                if(grid::get_value_text(row.at(2u)) == parent_target)
                {
                    if(!visited.insert(index).second)
                    {
                        throw designer_error(U"designer_tree_cycle", "visited.insert(index).second");
                    }

                    u32string name = grid::get_value_text(row.at(0u));
                    result.push_back(tree_node_t{name, grid::get_value_text(row.at(1u)), build_tree_node_list(row_list, name, visited)});
                }
            }

            return result;
        }

        void apply_collection(design_document &document, uint64_t key, const u32string &mode, const vector<vector<grid_value_t>> &row_list)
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

                    document.set_property(key, U"item_list", text_list);
                    document.set_property(key, U"selected_index", int64_t{-1});
                }
                else if(mode == U"row_list")
                {
                    auto value = row_list;

                    if(document.get_node(key).type == U"listview")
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
                        string encoded_width = convert_u32str_to_str(grid::get_value_text(row.at(1u)));
                        uint64_t width = DEFAULT_COLUMN_WIDTH;

                        if(!encoded_width.empty())
                        {
                            auto parsed = from_chars(encoded_width.data(), encoded_width.data() + encoded_width.size(), width);

                            if((parsed.ec != errc{}) || (parsed.ptr != (encoded_width.data() + encoded_width.size())))
                            {
                                throw designer_error(U"designer_column_width", "width is an unsigned integer");
                            }
                        }

                        if(width == 0u)
                        {
                            throw designer_error(U"designer_column_width", "width > 0u");
                        }

                        optional<size_t> source_index;

                        if(row.size() > size_t{2u})
                        {
                            string encoded_index = convert_u32str_to_str(grid::get_value_text(row[2u]));

                            if(!encoded_index.empty())
                            {
                                size_t index = 0u;
                                auto parsed = from_chars(encoded_index.data(), encoded_index.data() + encoded_index.size(), index);

                                if(((parsed.ec != errc{}) || (parsed.ptr != (encoded_index.data() + encoded_index.size()))) || ((index >= previous_column_list.size()) || !used_source_set.insert(index).second))
                                {
                                    throw designer_error(U"designer_collection", "column identity is valid and unique");
                                }

                                source_index = index;
                            }
                        }

                        bool editable = source_index ? previous_column_list[*source_index].editable : (document.get_node(key).type == U"grid");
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
                else if(mode == U"node_list")
                {
                    set<size_t> visited;
                    set<u32string> name_set;

                    for(const auto &row : row_list)
                    {
                        u32string name = grid::get_value_text(row.at(0u));

                        if(name.empty() || !name_set.insert(name).second)
                        {
                            throw designer_error(U"designer_duplicate_name", "!name.empty() && name_set.insert(name).second");
                        }
                    }

                    auto result = build_tree_node_list(row_list, {}, visited);

                    if(visited.size() != row_list.size())
                    {
                        throw designer_error(U"designer_tree_cycle", "visited.size() == row_list.size()");
                    }

                    document.set_node_list(key, move(result));
                }

                auto probe_document = make_shared<design_document>();
                probe_document->load_json_text(document.get_json_text());
                auto probe = make_shared<design_surface>(U"collection_validation");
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

            vector<page_change_t> page_list;
            set<uint64_t> original_key_set;
            vector<uint64_t> original_key_list;

            for(const auto &child : document.get_node(key).child_list)
            {
                if(child.collection_name == U"tabpage_list")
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
                    string encoded = convert_u32str_to_str(grid::get_value_text(row[2u]));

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
            auto preview = get_active_view();
            auto tab = preview ? dynamic_pointer_cast<tabcontrol>(preview->surface->get_preview_control(key)) : shared_ptr<tabcontrol>{};
            int64_t selected = tab ? tab->get_selected_index() : int64_t{-1};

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

                int64_t selected_index = page_list.empty() ? int64_t{-1} : int64_t{0};

                for(size_t index = 0u;index < page_list.size();index++)
                {
                    auto &page = page_list[index];

                    if(page.key == 0u)
                    {
                        page.key = document.add_control(key, U"tabpage", page.name, U"tabpage_list", page.text);
                    }
                    else
                    {
                        document.rename_node(page.key, page.name);
                        document.set_collection_text(page.key, page.text);
                    }

                    document.move_node(page.key, key, U"tabpage_list", index);

                    if(page.key == selected_key)
                    {
                        selected_index = static_cast<int64_t>(index);
                    }
                }

                document.set_property(key, U"selected_index", selected_index);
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
            auto view = get_active_view();

            if((view == nullptr) || (view->surface->get_selection_list().size() != size_t{1u}))
            {
                return;
            }

            uint64_t key = view->surface->get_selection_list().front();
            const auto &node = view->document->get_node(key);

            if(node.type != U"tabcontrol")
            {
                return;
            }

            vector<vector<grid_value_t>> row_list;

            for(const auto &page : node.child_list)
            {
                if(page.collection_name == U"tabpage_list")
                {
                    row_list.push_back({page.name, page.collection_text, get_number_text(page.key)});
                }
            }

            auto document = view->document;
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
                    error = convert_str_to_u32str(get_error_message(failure));
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void edit_toolbar()
        {
            auto view = get_active_view();

            if((view == nullptr) || (view->surface->get_selection_list().size() != size_t{1u}))
            {
                return;
            }

            uint64_t key = view->surface->get_selection_list().front();
            const auto &node = view->document->get_node(key);

            if(node.type != U"toolbar")
            {
                return;
            }

            auto document = view->document;
            auto dialog_window = make_shared<designer_toolbar_dialog>(U"designer_toolbar");

            dialog_window->set_source(node.button_list, [this, document, key](designer_toolbar_dialog &source_dialog, u32string &error)
            {
                document->begin_transaction();

                try
                {
                    document->set_button_list(key, source_dialog.get_button_list());
                    auto validation_document = make_shared<design_document>();
                    validation_document->load_json_text(document->get_json_text());
                    auto validation_surface = make_shared<design_surface>(U"toolbar_validation");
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
                    error = convert_str_to_u32str(get_error_message(failure));
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void edit_menu()
        {
            auto view = get_active_view();

            if(view == nullptr)
            {
                return;
            }

            auto document = view->document;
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
                    error = convert_str_to_u32str(get_error_message(failure));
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

            auto view = get_active_view();

            if((view == nullptr) || view->surface->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = view->surface->get_selection_list().front();
            const auto &node = view->document->get_node(key);
            vector<grid_column_t> column_list;
            vector<vector<grid_value_t>> row_list;
            u32string mode;
            auto actual = view->surface->get_preview_control(key);
            property_container property_map;
            control_access::get_property_container(*actual, property_map);

            if(property_map.contains(U"item_list"))
            {
                mode = U"item_list";
                column_list = {grid_column_t{language.get_text(U"text"), 860u, true}};

                for(const auto &text : property_map.get_property<vector<u32string>>(U"item_list"))
                {
                    row_list.push_back({text});
                }
            }
            else if((node.type == U"grid") || (node.type == U"listview"))
            {
                mode = U"column_list";
                column_list = {grid_column_t{language.get_text(U"text"), 600u, true}, grid_column_t{language.get_text(U"property_width"), 240u, true}};

                for(size_t index = 0u;index < node.column_list.size();index++)
                {
                    const auto &column = node.column_list[index];
                    row_list.push_back({column.text, static_cast<int64_t>(column.width), get_number_text(static_cast<uint64_t>(index))});
                }
            }
            else if(node.type == U"treeview")
            {
                mode = U"node_list";
                column_list = {grid_column_t{language.get_text(U"property_name"), 240u, true}, grid_column_t{language.get_text(U"text"), 400u, true}, grid_column_t{language.get_text(U"parent"), 240u, true}};
                append_tree_row(node.node_list, {}, row_list);
            }
            else
            {
                return;
            }

            auto document = view->document;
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
                    error = convert_str_to_u32str(get_error_message(failure));
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void edit_row_collection()
        {
            auto view = get_active_view();

            if((view == nullptr) || view->surface->get_selection_list().empty())
            {
                return;
            }

            uint64_t key = view->surface->get_selection_list().front();
            auto item = dynamic_pointer_cast<grid>(view->surface->get_preview_control(key));

            if(!item || item->get_column_list().empty())
            {
                return;
            }

            auto column_list = item->get_column_list();

            for(auto &column : column_list)
            {
                column.editable = true;
            }

            vector<vector<grid_value_t>> row_list;

            for(uint64_t row = 0u;row < item->get_row_count();row++)
            {
                vector<grid_value_t> cell_list;

                for(size_t column = 0u;column < column_list.size();column++)
                {
                    cell_list.push_back(item->get_cell_value(row, static_cast<uint64_t>(column)));
                }

                row_list.push_back(move(cell_list));
            }

            auto document = view->document;
            auto dialog_window = make_shared<designer_table_dialog>(U"designer_row_collection");
            dialog_window->set_title(language.get_text(U"edit_row_list"));

            dialog_window->set_source(move(column_list), move(row_list), [this, document, key](const vector<vector<grid_value_t>> &row, u32string &error)
            {
                try
                {
                    apply_collection(*document, key, U"row_list", row);

                    defer([this, document]()
                    {
                        refresh_all_document(document);
                    });

                    return true;
                }
                catch(const exception &failure)
                {
                    error = convert_str_to_u32str(get_error_message(failure));
                    return false;
                }
            });

            show_dialog(dialog_window);
        }

        void close_document_page(uint64_t page_id)
        {
            auto found = ranges::find_if(document_list, [page_id](const document_view_t &view)
            {
                return view.page->get_id() == page_id;
            });

            if(found == document_list.end())
            {
                return;
            }

            auto document = found->document;

            if(!document->get_dirty())
            {
                remove_document(document);
                return;
            }

            tabcontrol_document->set_selected_index(static_cast<int64_t>(distance(document_list.begin(), found)));
            request_close_document();
        }

        vector<u32string> get_toolbox_type_list() const
        {
            const vector<u32string> PREFERRED_TYPE_LIST{U"label", U"textbox", U"combobox", U"button", U"checkbox", U"radiobutton", U"numericupdown", U"slider", U"progressbar", U"listbox", U"listview", U"treeview", U"grid", U"panel", U"scrollpanel", U"tabcontrol", U"splitter", U"image", U"screen", U"toolbar"};
            auto registered = registry->get_type_list();
            vector<u32string> result;

            for(const auto &type : PREFERRED_TYPE_LIST)
            {
                if(ranges::find(registered, type) != registered.end())
                {
                    result.push_back(type);
                }
            }

            for(const auto &type : registered)
            {
                if(((type == U"menubar") || (type == U"window")) || ((type == U"toolbutton") || (type == U"toolseparator")))
                {
                    continue;
                }

                if(ranges::find(result, type) == result.end())
                {
                    result.push_back(type);
                }
            }

            return result;
        }

        void create_interface()
        {
            create_menu();
            toolbar_command = make_shared<toolbar>(U"toolbar_command");
            toolbar_command->set_tool_size(static_cast<size_t>(TOOLBAR_HEIGHT));
            toolbar_command->set_spacing(TOOLBAR_SPACING);
            toolbar_command->set_rect(rectangle_t{MARGIN, WORK_TOP - TOOLBAR_HEIGHT, WINDOW_WIDTH - (MARGIN * uint64_t{2u}), TOOLBAR_HEIGHT});
            owner.get_control_list().add(toolbar_command);
            add_toolbar(U"new_file");
            add_toolbar(U"open_file");
            add_toolbar(U"save_file");
            add_toolbar_separator(U"separator_file");
            add_toolbar(U"undo");
            add_toolbar(U"redo");
            add_toolbar_separator(U"separator_history");
            add_toolbar(U"cut");
            add_toolbar(U"copy");
            add_toolbar(U"paste");
            add_toolbar_separator(U"separator_clipboard");
            add_toolbar(U"zoom_out");
            add_toolbar(U"zoom_reset");
            add_toolbar(U"zoom_in");
            add_toolbar_separator(U"separator_zoom");
            add_toolbar(U"run_preview");
            splitter_workspace = make_shared<splitter>(U"splitter_workspace");
            splitter_navigation = make_shared<splitter>(U"splitter_navigation");
            splitter_navigation->set_orientation(U"horizontal");
            splitter_editor = make_shared<splitter>(U"splitter_editor");
            panel_toolbox_group = make_shared<panel>(U"panel_toolbox_group");
            panel_tree_group = make_shared<panel>(U"panel_tree_group");
            uint64_t initial_width = WINDOW_WIDTH - (MARGIN * uint64_t{2u});
            uint64_t initial_height = ((WINDOW_HEIGHT - MARGIN) - WORK_TOP) - WORK_INSET;
            uint64_t editor_width = (initial_width - SPLITTER_WIDTH) - TOOLBOX_WIDTH;
            splitter_workspace->set_split_position(static_cast<double>(TOOLBOX_WIDTH) / static_cast<double>(initial_width - SPLITTER_WIDTH));
            splitter_editor->set_split_position(static_cast<double>((editor_width - SPLITTER_WIDTH) - INSPECTOR_WIDTH) / static_cast<double>(editor_width - SPLITTER_WIDTH));
            splitter_navigation->set_split_position((static_cast<double>(initial_height) * 0.5) / static_cast<double>(initial_height - SPLITTER_WIDTH));
            owner.get_control_list().add(splitter_workspace);
            splitter_workspace->get_control_list().add(splitter_navigation);
            splitter_workspace->get_control_list().add(splitter_editor);
            splitter_navigation->get_control_list().add(panel_toolbox_group);
            splitter_navigation->get_control_list().add(panel_tree_group);
            label_toolbox = make_shared<label>(U"label_toolbox");
            label_toolbox->set_text(language.get_text(U"toolbox"));
            label_toolbox->set_rect(rectangle_t{MARGIN, WORK_TOP + 8u, TOOLBOX_WIDTH, 32u});
            panel_toolbox_group->get_control_list().add(label_toolbox);
            panel_toolbox = make_shared<scrollpanel>(U"panel_toolbox");
            panel_toolbox->set_rect(rectangle_t{MARGIN, WORK_TOP + 44u, TOOLBOX_WIDTH, 360u});
            panel_toolbox->set_horizontal_scrollbar_visible(false);
            tool_type_list.clear();
            toolbox_button_list.clear();
            uint64_t tool_button_top = 0u;

            for(const auto &type : get_toolbox_type_list())
            {
                if(((type == U"window") || (type == U"menuitem")) || (type == U"tabpage"))
                {
                    continue;
                }

                auto tool_button = make_shared<designer_toolbox_button>(U"button_tool_" + type, type);
                tool_button->set_text(type);
                tool_button->set_rect(rectangle_t{0u, tool_button_top, TOOLBOX_WIDTH - TOOLBOX_SCROLLBAR_GUTTER, TOOL_BUTTON_HEIGHT});

                tool_button->overlay_handler = [this, type](render_context &context)
                {
                    if(toolbox_drag_type == type)
                    {
                        render_toolbox_drag(context);
                    }
                };

                if(type == U"menubar")
                {
                    tool_button->on_click += [this](control_base &, event_data_t &)
                    {
                        defer([this]()
                        {
                            execute_command(U"edit_menu");
                        });
                    };
                }

                tool_button->on_pointer_down += [this, type](control_base &, event_data_t &event)
                {
                    if(type == U"menubar")
                    {
                        return;
                    }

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
                    toolbox_drag_hand = event.data.contains(U"pointer") ? event.data.get_property<u32string>(U"pointer") : u32string{};
                    toolbox_drag_left = event.data.get_property<double>(U"left");
                    toolbox_drag_top = event.data.get_property<double>(U"top");
                    owner.invalidate();
                };

                tool_button->on_pointer_move += [this](control_base &, event_data_t &event)
                {
                    auto hand = event.data.contains(U"pointer") ? event.data.get_property<u32string>(U"pointer") : u32string{};

                    if((toolbox_drag_active && (hand == toolbox_drag_hand)) && event.data.contains(U"left"))
                    {
                        toolbox_drag_left = event.data.get_property<double>(U"left");
                        toolbox_drag_top = event.data.get_property<double>(U"top");
                        owner.invalidate();
                    }
                };

                tool_button->on_pointer_up += [this](control_base &, event_data_t &event)
                {
                    auto hand = event.data.contains(U"pointer") ? event.data.get_property<u32string>(U"pointer") : u32string{};

                    if(!toolbox_drag_active || (hand != toolbox_drag_hand))
                    {
                        return;
                    }

                    if(event.data.contains(U"left") && event.data.contains(U"top"))
                    {
                        toolbox_drag_left = event.data.get_property<double>(U"left");
                        toolbox_drag_top = event.data.get_property<double>(U"top");
                    }

                    render_rectangle_t placement;
                    render_rectangle_t parent_rectangle;
                    bool valid = get_toolbox_placement(placement, parent_rectangle);
                    bool cancelled = event.data.contains(U"cancelled") && event.data.get_property<bool>(U"cancelled");
                    auto type = toolbox_drag_type;
                    auto view = get_active_view();
                    double left = toolbox_drag_left;
                    double top = toolbox_drag_top;
                    toolbox_drag_active = false;
                    cancel_toolbox_drag();
                    owner.invalidate();

                    if((valid && !cancelled) && view)
                    {
                        auto origin = scrollpanel::get_unclipped_rectangle(*view->surface);

                        try
                        {
                            if(view->surface->create_control_at(type, left - origin.left, top - origin.top))
                            {
                                update_surface_extent(*view);
                                refresh_inspector();
                            }
                        }
                        catch(const exception &error)
                        {
                            report_error(error);
                        }
                    }
                };

                tool_button->on_key_down += [this](control_base &, event_data_t &event)
                {
                    if(event.data.contains(U"key") && (parse_keyboard_key(event.data.get_property<u32string>(U"key")) == keyboard_key_t::escape))
                    {
                        cancel_toolbox_drag();
                    }
                };

                panel_toolbox->get_control_list().add(tool_button);
                toolbox_button_list.push_back(tool_button);
                tool_type_list.push_back(type);
                tool_button_top += TOOL_BUTTON_HEIGHT + TOOL_BUTTON_GAP;
            }

            panel_toolbox_group->get_control_list().add(panel_toolbox);
            label_tree = make_shared<label>(U"label_object_tree");
            label_tree->set_text(language.get_text(U"object_tree"));
            label_tree->set_rect(rectangle_t{MARGIN, WORK_TOP + 416u, TOOLBOX_WIDTH, 32u});
            panel_tree_group->get_control_list().add(label_tree);
            treeview_object = make_shared<treeview>(U"treeview_object");
            treeview_object->set_clear_selection_on_blank_click(true);
            treeview_object->set_rect(rectangle_t{MARGIN, WORK_TOP + 452u, TOOLBOX_WIDTH, 380u});
            panel_tree_group->get_control_list().add(treeview_object);
            tabcontrol_document = make_shared<tabcontrol>(U"tabcontrol_document");
            tabcontrol_document->set_rect(rectangle_t{284u, WORK_TOP + 8u, 1056u, 840u});
            tabcontrol_document->set_page_close_button_visible(true);
            weak_ptr<uint8_t> document_lifetime = lifetime;

            tabcontrol_document->on_page_close += [this, document_lifetime](control_base &, event_data_t &event)
            {
                if(!document_lifetime.expired() && event.data.contains(U"page_id"))
                {
                    uint64_t page_id = event.data.get_property<uint64_t>(U"page_id");

                    defer([this, page_id]()
                    {
                        close_document_page(page_id);
                    });
                }
            };

            splitter_editor->get_control_list().add(tabcontrol_document);
            grid_property = make_shared<propertygrid>(U"grid_property");
            grid_property->get_table().set_clear_selection_on_blank_click(true);
            grid_property->set_rect(rectangle_t{1356u, WORK_TOP + 8u, INSPECTOR_WIDTH, 840u});
            weak_ptr<uint8_t> property_lifetime = lifetime;

            grid_property->on_action_requested += [this, property_lifetime](control_base &, event_data_t &event)
            {
                if(!property_lifetime.expired() && event.data.contains(U"command"))
                {
                    auto command = event.data.get_property<u32string>(U"command");

                    defer([this, command]()
                    {
                        execute_command(command);
                    });
                }
            };

            splitter_editor->get_control_list().add(grid_property);

            treeview_object->on_selection_changed += [this](control_base &, event_data_t &)
            {
                if(refreshing)
                {
                    return;
                }

                auto view = get_active_view();
                auto found = tree_key_map.find(treeview_object->get_selected_node());

                if(view != nullptr)
                {
                    view->surface->set_selection_list((found == tree_key_map.end()) ? vector<uint64_t>{} : vector<uint64_t>{found->second});

                    defer([this]()
                    {
                        refresh_inspector();
                    });
                }
            };

            tabcontrol_document->on_selection_changed += [this](control_base &, event_data_t &)
            {
                cancel_toolbox_drag();

                if(!refreshing)
                {
                    auto view = get_active_view();

                    if(view != nullptr)
                    {
                        view->surface->set_tool_type({});
                    }

                    refresh_inspector();
                }
            };

            owner.on_closing += [this](control_base &, event_data_t &event)
            {
                if(!force_close)
                {
                    event.data.insert(U"cancel", true);

                    defer([this]()
                    {
                        request_exit();
                    });
                }
            };

            weak_ptr<uint8_t> layout_lifetime = lifetime;

            for(const auto &divider : {splitter_workspace, splitter_navigation, splitter_editor})
            {
                divider->on_split_position_changed += [this, layout_lifetime](control_base &, event_data_t &)
                {
                    if(!layout_lifetime.expired())
                    {
                        update_layout();
                    }
                };
            }

            owner.on_size_changed += [this](control_base &, event_data_t &)
            {
                update_layout();
            };

            update_layout();
        }

    public:
        explicit implementation(designer_window &window) : owner(window), registry(make_shared<designer_control_registry>())
        {
            owner.set_title(language.get_text(U"title"));
            owner.set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
            owner.set_position({-(owner.get_physical_width() * 0.5), owner.get_physical_height() * 0.5, INITIAL_DEPTH_OFFSET});
            create_interface();
            create_document();
        }

        ~implementation()
        {
            cancel_toolbox_drag();
            lifetime.reset();
            owner.on_closing.clear();
            owner.on_size_changed.clear();

            if(active_dialog && !active_dialog->get_closed())
            {
                active_dialog->on_dialog_finished.clear();
                active_dialog->on_closed.clear();
                active_dialog->close("cancel", true);
            }

            for(auto &view : document_list)
            {
                stop_preview(view);
                view.surface->command_handler = {};
                view.surface->on_selection_changed.clear();
                view.surface->on_design_changed.clear();
                view.surface->on_error.clear();
                view.surface->on_key_down.clear();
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
            return index ? document_list[*index].surface : nullptr;
        }

        void create_document()
        {
            add_document(make_shared<design_document>(U"form_window_" + get_number_text(next_document)));
        }

        void open_document(const filesystem::path &path)
        {
            filesystem::path normalized = filesystem::weakly_canonical(path);

            for(size_t index = 0u;index < document_list.size();index++)
            {
                const auto &existing = document_list[index].document->get_path();

                if(!existing.empty() && (filesystem::weakly_canonical(existing) == normalized))
                {
                    tabcontrol_document->set_selected_index(static_cast<int64_t>(index));
                    return;
                }
            }

            auto document = make_shared<design_document>();
            document->load(path);
            configuration.set_last_directory(filesystem::absolute(path).parent_path());
            add_document(move(document));
        }

        void save_document(const filesystem::path &path)
        {
            auto document = get_active_document();

            if(document)
            {
                document->save(path);
                configuration.set_last_directory(filesystem::absolute(path).parent_path());
                refresh_all_document(document);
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

        bool set_selected_property(const u32string &name, property_value value, u32string &error, const string &field)
        {
            auto view = get_active_view();

            if((view == nullptr) || view->surface->get_selection_list().empty())
            {
                return false;
            }

            auto document = view->document;
            auto selected = view->surface->get_selection_list();
            document->begin_transaction();

            try
            {
                for(uint64_t key : selected)
                {
                    if(name != U"menu_enabled")
                    {
                        auto actual = view->surface->get_preview_control(key);
                        auto property_list = registry->get_property_list(*actual);
                        auto descriptor = ranges::find(property_list, name, &designer_property_t::name);

                        if((descriptor == property_list.end()) || descriptor->read_only)
                        {
                            throw designer_error(U"designer_property", "descriptor exists and is writable");
                        }
                    }

                    if(name == U"menu_enabled")
                    {
                        const auto &node = document->get_node(key);

                        if(node.type != U"window")
                        {
                            throw designer_error(U"designer_property", "node.type == window");
                        }

                        optional<uint64_t> menu_key;

                        for(const auto &child : node.child_list)
                        {
                            if((child.type == U"menubar") && (child.collection_name == U"menu"))
                            {
                                menu_key = child.key;
                                break;
                            }
                        }

                        bool menu_enabled = get<bool>(value);

                        if(menu_enabled && !menu_key)
                        {
                            document->add_control(key, U"menubar", U"menu_main", U"menu");
                        }
                        else if(!menu_enabled && menu_key)
                        {
                            document->set_property(*menu_key, U"visible", false);
                        }
                        else if(menu_enabled && menu_key)
                        {
                            document->set_property(*menu_key, U"visible", true);
                        }
                    }
                    else if(name == U"name")
                    {
                        if(selected.size() != size_t{1u})
                        {
                            throw designer_error(U"designer_single_selection", "selection_list.size() == 1u");
                        }

                        document->rename_node(key, get<u32string>(value));
                    }
                    else
                    {
                        property_value updated = value;

                        if(!field.empty())
                        {
                            property_value previous;
                            const auto &node = document->get_node(key);

                            if(node.property_map.contains(name))
                            {
                                previous = node.property_map.get_value(name);
                            }
                            else
                            {
                                auto property_list = registry->get_property_list(*view->surface->get_preview_control(key));

                                auto found = ranges::find_if(property_list, [&name](const designer_property_t &property)
                                {
                                    return property.name == name;
                                });

                                if(found == property_list.end())
                                {
                                    throw designer_error(U"designer_property", "property != property_list.end()");
                                }

                                previous = found->value;
                            }

                            json original = design_serialization::encode_property(previous);
                            json replacement = design_serialization::encode_property(value);
                            original.at("value").at(field) = replacement.at("value").at(field);
                            updated = design_serialization::decode_property(original);
                        }

                        document->set_property(key, name, move(updated));
                    }
                }

                auto probe = make_shared<design_surface>(U"property_validation");
                probe->set_document(document, registry);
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
                error = convert_str_to_u32str(get_error_message(failure));
                return false;
            }
        }

        void reparent_selection(uint64_t parent_target)
        {
            auto view = get_active_view();

            if(view == nullptr)
            {
                return;
            }

            auto container = dynamic_pointer_cast<container_control>(view->surface->get_preview_control(parent_target));

            if(auto tab = dynamic_pointer_cast<tabcontrol>(container))
            {
                auto selected_page = tab->get_selected_page();

                if(selected_page == nullptr)
                {
                    throw designer_error(U"designer_parent_container", "selected_page != nullptr");
                }

                for(const auto &child : view->document->get_node(parent_target).child_list)
                {
                    if(child.name == selected_page->get_name())
                    {
                        parent_target = child.key;
                        break;
                    }
                }

                container = dynamic_pointer_cast<container_control>(view->surface->get_preview_control(parent_target));
            }

            if(!container)
            {
                throw designer_error(U"designer_parent_container", "dynamic_pointer_cast<container_control>(parent) != nullptr");
            }

            auto selected = get_top_selection(*view);
            auto parent_rectangle = scrollpanel::get_unclipped_rectangle(*container);
            double origin_left = parent_rectangle.left;
            double origin_top = parent_rectangle.top;

            if(auto scrolling = dynamic_pointer_cast<scrollpanel>(container))
            {
                origin_left -= static_cast<double>(control_access::get_horizontal_scroll_offset(*scrolling));
                origin_top -= static_cast<double>(control_access::get_vertical_scroll_offset(*scrolling));
            }

            unordered_map<uint64_t, rectangle_t> rectangle_map;

            for(uint64_t key : selected)
            {
                auto previous = scrollpanel::get_unclipped_rectangle(*view->surface->get_preview_control(key));
                double left = previous.left - origin_left;
                double top = previous.top - origin_top;

                if((left < 0.0) || (top < 0.0))
                {
                    throw designer_error(U"designer_parent_negative_position", "left >= 0.0 && top >= 0.0");
                }

                auto local_rectangle = view->surface->get_preview_control(key)->get_rect();
                local_rectangle.left = get_logical_coordinate(left);
                local_rectangle.top = get_logical_coordinate(top);
                rectangle_map.emplace(key, local_rectangle);
            }

            run_transaction(*view, [view, parent_target, container, selected, rectangle_map]()
            {
                for(uint64_t key : selected)
                {
                    view->document->move_node(key, parent_target, container->get_child_collection_name(), view->document->get_node(parent_target).child_list.size());
                    view->document->set_property(key, U"rect", rectangle_map.at(key));
                }
            });
        }

        void request_close_document()
        {
            auto view = get_active_view();

            if(view == nullptr)
            {
                return;
            }

            auto document = view->document;

            if(!document->get_dirty())
            {
                remove_document(document);
                return;
            }

            auto dialog_window = make_shared<messagebox>(U"designer_unsaved");
            dialog_window->set_title(language.get_text(U"unsaved"));
            dialog_window->set_icon(messagebox_icon_t::question);
            dialog_window->set_message((language.get_text(U"save_prompt") + U" : ") + document->get_root().name);
            dialog_window->set_button_list({messagebox_button_t{U"save", language.get_text(U"save_file")}, messagebox_button_t{U"discard", language.get_text(U"discard")}, messagebox_button_t{U"cancel", language.get_text(U"cancel")}});
            weak_ptr<messagebox> weak_dialog = dialog_window;

            dialog_window->on_dialog_finished += [this, weak_dialog, document](control_base &, event_data_t &)
            {
                auto current = weak_dialog.lock();

                if(!current)
                {
                    return;
                }

                string result = current->get_dialog_result().is_string() ? current->get_dialog_result().get<string>() : string{};

                defer([this, document, result]()
                {
                    if(result == "discard")
                    {
                        remove_document(document);
                    }
                    else if(result == "save")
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
                });
            };

            show_dialog(dialog_window);
        }

        void execute_command(const u32string &command)
        {
            try
            {
                auto view = get_active_view();

                if(view != nullptr)
                {
                    view->surface->cancel_interaction();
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
                    if((view != nullptr) && !view->document->get_path().empty())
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
                    if(view != nullptr)
                    {
                        if(command == U"undo")
                        {
                            view->document->undo();
                        }
                        else
                        {
                            view->document->redo();
                        }

                        refresh_document(*view);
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
                else if(command == U"edit_tabpage_list")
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
                else if(command == U"stop_preview")
                {
                    if(view != nullptr)
                    {
                        stop_preview(*view);
                        refresh_preview_command();
                    }
                }
                else if(command == U"run_preview")
                {
                    toggle_preview();
                }
                else if((view != nullptr) && command.starts_with(U"zoom_"))
                {
                    double zoom = view->surface->get_zoom();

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

                    view->surface->set_zoom(zoom);
                    update_surface_extent(*view);
                }
            }
            catch(const exception &error)
            {
                report_error(error);
            }
        }
};

designer_window::designer_window(const u32string &name) : window(name), state(make_unique<implementation>(*this))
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

bool designer_window::set_selected_property(const u32string &name, property_value value, u32string &error, const string &field)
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