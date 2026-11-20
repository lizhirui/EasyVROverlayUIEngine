#include "propertygrid.h"
#include "design_property_map.h"
#include <json.hpp>
#include "application_support.h"
#include "designer_propertygrid_ui.h"
#include "designer_error.h"
#include "document/design_serialization.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <memory>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace std;
using namespace easyvrui;

class propertygrid::property_textbox : public textbox
{
    private:
        function<bool(textbox &, const u32string &)> validator;

    public:
        explicit property_textbox(const u32string &name, function<bool(textbox &, const u32string &)> callback) : textbox(name), validator(move(callback))
        {
        }

        virtual void set_text(const u32string &value) override
        {
            if(!validator || validator(*this, value))
            {
                textbox::set_text(value);
            }
        }
};

class propertygrid::property_table : public grid
{
    private:
        function<void(control_input_event_args_t &)> click_handler;

    public:
        using grid::get_scroll_offset;
        using grid::set_horizontal_scroll_offset;

        explicit property_table(const u32string &name, function<void(control_input_event_args_t &)> handler) : grid(name), click_handler(move(handler))
        {
            set_horizontal_scrollbar_enabled(false);
        }

        void process_input(control_input_event_args_t &event) override
        {
            auto retained = get_retained_owner();
            grid::process_input(event);

            if(event.type == control_input_type_t::click)
            {
                click_handler(event);
            }
        }
};

class propertygrid::checked_dropdown : public combobox
{
    private:
        static constexpr double MARK_SIZE = 18.0;
        static constexpr double MARK_PADDING = 6.0;
        static constexpr double CHECK_START_X_RATIO = 0.2;
        static constexpr double CHECK_START_Y_RATIO = 0.5;
        static constexpr double CHECK_MIDDLE_X_RATIO = 0.4;
        static constexpr double CHECK_MIDDLE_Y_RATIO = 0.75;
        static constexpr double CHECK_END_X_RATIO = 0.82;
        static constexpr double CHECK_END_Y_RATIO = 0.2;
        vector<u32string> checked_list;
        bool reopen_requested = false;
        int64_t keyboard_index = 0;

        void toggle_item(int64_t index)
        {
            if((index < 0) || (static_cast<size_t>(index) >= get_item_list().get_size()))
            {
                return;
            }

            auto value = get_item_list()[static_cast<size_t>(index)];
            auto found = ranges::find(checked_list, value);

            if(found == checked_list.end())
            {
                checked_list.push_back(value);
            }
            else
            {
                checked_list.erase(found);
            }

            invalidate();
        }

    public:
        explicit checked_dropdown(const u32string &name) : combobox(name)
        {
        }

        void set_checked_list(const vector<u32string> &value)
        {
            if(checked_list != value)
            {
                checked_list = value;
                invalidate();
            }
        }

        const vector<u32string> &get_checked_list() const
        {
            return checked_list;
        }

        void set_selected_index(int64_t value) override
        {
            if(value >= 0)
            {
                keyboard_index = value;
                reopen_requested = true;
                toggle_item(value);
            }
        }

        void process_input(control_input_event_args_t &event) override
        {
            combobox::process_input(event);

            if((event.type == control_input_type_t::click) && reopen_requested)
            {
                reopen_requested = false;
                set_dropped_down(true);
            }

            if(event.type == control_input_type_t::focus_out)
            {
                reopen_requested = false;
                set_dropped_down(false);
            }

            if(event.type == control_input_type_t::key_down)
            {
                const auto &key = event.key;

                if(((key == U"Up") || (key == U"Down")) || ((key == U"Home") || (key == U"End")))
                {
                    int64_t count = static_cast<int64_t>(get_item_list().get_size());

                    if(count > 0)
                    {
                        keyboard_index = clamp(keyboard_index + ((key == U"Down") ? int64_t{1} : int64_t{-1}), int64_t{0}, count - int64_t{1});

                        if((key == U"Home") || (key == U"End"))
                        {
                            keyboard_index = (key == U"Home") ? int64_t{0} : (count - int64_t{1});
                        }
                    }

                    set_dropped_down(true);
                    invalidate();
                    event.handled = true;
                }
                else if((key == U"Space") || (key == U" "))
                {
                    toggle_item(keyboard_index);
                    set_dropped_down(true);
                    event.handled = true;
                }
            }
        }

        void render(render_context &context) const override
        {
            combobox::render(context);
            auto rectangle = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, render_style::COMBOBOX_BUTTON_WIDTH);
            u32string summary;

            for(const auto &value : get_item_list().get_item_list())
            {
                if(ranges::find(checked_list, value) != checked_list.end())
                {
                    if(!summary.empty())
                    {
                        summary += U", ";
                    }

                    summary += value;
                }
            }

            context.push_clip(rectangle);
            context.draw_text(summary, get_font(), rectangle, get_foreground_color());
            context.pop_clip();
        }

        void render_overlay(render_context &context) const override
        {
            if(!get_dropped_down())
            {
                return;
            }

            auto rectangle = context.get_popup_rectangle(*this);
            context.fill(rectangle, get_background_color());
            context.push_clip(rectangle);
            int64_t hover = context.get_hovered_item(*this);
            const auto &value_list = get_item_list().get_item_list();
            size_t offset = static_cast<size_t>(min(get_scroll_offset(), static_cast<uint64_t>(value_list.size())));

            for(size_t index = offset;index < value_list.size();index++)
            {
                double top = rectangle.top + (static_cast<double>(index - offset) * static_cast<double>(get_row_height()));

                if(top >= (rectangle.top + rectangle.height))
                {
                    break;
                }

                render_rectangle_t row{rectangle.left, top, rectangle.width, static_cast<double>(get_row_height())};

                if(hover == static_cast<int64_t>(index))
                {
                    context.fill(row, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
                }

                render_rectangle_t mark{row.left + MARK_PADDING, row.top + ((row.height - MARK_SIZE) * 0.5), MARK_SIZE, MARK_SIZE};
                uint32_t color = get_foreground_color();
                context.outline(mark, color);

                if(ranges::find(checked_list, value_list[index]) != checked_list.end())
                {
                    context.draw_line(mark.left + (mark.width * CHECK_START_X_RATIO), mark.top + (mark.height * CHECK_START_Y_RATIO), mark.left + (mark.width * CHECK_MIDDLE_X_RATIO), mark.top + (mark.height * CHECK_MIDDLE_Y_RATIO), color);
                    context.draw_line(mark.left + (mark.width * CHECK_MIDDLE_X_RATIO), mark.top + (mark.height * CHECK_MIDDLE_Y_RATIO), mark.left + (mark.width * CHECK_END_X_RATIO), mark.top + (mark.height * CHECK_END_Y_RATIO), color);
                }

                auto text_rectangle = context.get_inset_rectangle(row, MARK_SIZE + (MARK_PADDING * 2.0), MARK_PADDING);
                context.draw_text(value_list[index], get_font(), text_rectangle, color);
            }

            context.pop_clip();
            context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
        }
};

nlohmann::json propertygrid::get_raw_value(const row_t &row) const
{
    auto encoded = design_serialization::encode_property(row.value);
    return row.field.empty() ? encoded.at("value") : encoded.at("value").at(row.field);
}

void propertygrid::add_property(const designer_property_t &property)
{
    auto append_row = [&](const string &field, bool read_only, designer_value_type_t type, designer_editor_type_t editor)
    {
        auto choice = property.choice_list.find(field);
        vector<grid_value_t> choice_list = (choice == property.choice_list.end()) ? vector<grid_value_t>{} : choice->second;

        if((editor == designer_editor_type_t::boolean) && choice_list.empty())
        {
            choice_list = {true, false};
        }

        row_list.push_back(row_t{property.name, property.value, field, read_only, property.mixed, move(choice_list), property.action, editor == designer_editor_type_t::multi_choice, property.default_value, type, editor});
    };

    bool structure = property.editor == designer_editor_type_t::structure;
    append_row({}, property.read_only || structure, property.type, property.editor);

    if(!structure)
    {
        return;
    }

    if(property.type == designer_value_type_t::rectangle)
    {
        for(const string &field : {"left", "top", "width", "height"})
        {
            append_row(field, property.read_only, designer_value_type_t::uint64, designer_editor_type_t::number);
        }
    }
    else if(property.type == designer_value_type_t::vector3)
    {
        for(const string &field : {"x", "y", "z"})
        {
            append_row(field, property.read_only, designer_value_type_t::number, designer_editor_type_t::number);
        }
    }
    else if(property.type == designer_value_type_t::reference_object)
    {
        append_row("type", property.read_only, designer_value_type_t::text, designer_editor_type_t::choice);
    }
    else
    {
        throw designer_error(U"designer_property_type", "structured Designer property has declared fields");
    }
}

grid_value_t propertygrid::read_cell_value(uint64_t row, uint64_t column) const
{
    const auto &item = row_list.at(static_cast<size_t>(row));

    if(column == PROPERTY_COLUMN)
    {
        auto text = item.field.empty() ? item.name : form_designer_support::convert_str_to_u32str(item.field);
        return item.field.empty() ? text : (U"    " + text);
    }

    if(item.mixed)
    {
        return language.get_text(U"mixed_value");
    }

    auto value = get_raw_value(item);

    if(get_is_action_row(static_cast<size_t>(row)) && !get_is_color_row(static_cast<size_t>(row)))
    {
        return u32string(U"...");
    }

    if(item.field.empty() && value.is_object())
    {
        return u32string{};
    }

    if(value.is_boolean())
    {
        return value.get<bool>();
    }

    if(item.field.empty() && (item.editor == designer_editor_type_t::color))
    {
        ostringstream output;
        (((((output << "0x") << uppercase) << hex) << setw(static_cast<int32_t>(COLOR_DIGIT_COUNT))) << setfill('0')) << get<uint32_t>(item.value);
        return form_designer_support::convert_str_to_u32str(output.str());
    }

    return form_designer_support::convert_str_to_u32str(value.is_string() ? value.get<string>() : value.dump());
}

bool propertygrid::write_cell_value(size_t row, const grid_value_t &value, u32string &error)
{
    if((row >= row_list.size()) || (edit_revision != source_revision))
    {
        return false;
    }

    auto item = row_list.at(static_cast<size_t>(row));

    if(item.read_only || !edit_writer)
    {
        error = language.get_text(U"readonly");
        return false;
    }

    try
    {
        auto raw = get_raw_value(item);
        auto text = form_designer_support::convert_u32str_to_str(grid::get_value_text(value));
        nlohmann::json parsed;

        if(raw.is_string())
        {
            parsed = text;
        }
        else
        {
            parsed = nlohmann::json::parse(text);
        }

        if((raw.is_number_unsigned() && !parsed.is_number_unsigned()) || ((raw.is_number_integer() && !raw.is_number_unsigned()) && (!parsed.is_number_integer() || (parsed.is_number_unsigned() && (parsed.get<uint64_t>() > static_cast<uint64_t>(numeric_limits<int64_t>::max()))))))
        {
            throw designer_error(U"designer_number", "numeric property value fits its integer type");
        }

        auto encoded = design_serialization::encode_property(item.value);

        if(item.field.empty())
        {
            encoded["value"] = move(parsed);
        }
        else
        {
            encoded["value"][item.field] = move(parsed);
        }

        auto changed = design_serialization::decode_property(encoded);
        auto callback = edit_writer;
        uint64_t revision = source_revision;

        if(!callback(item.name, changed, item.field, error))
        {
            return false;
        }

        if(revision != source_revision)
        {
            return true;
        }

        for(auto &entry : row_list)
        {
            if(entry.name == item.name)
            {
                entry.value = changed;
                entry.mixed = false;
            }
        }

        return true;
    }
    catch(const exception &failure)
    {
        error = form_designer_support::convert_str_to_u32str(get_error_message(failure));
        return false;
    }
}

propertygrid::propertygrid(const u32string &name) : container_control(name, U"propertygrid")
{
    design_layout = make_shared<designer_propertygrid_ui>(U"__propertygrid_layout");
    auto &slot = *design_layout->blank_table;
    size_t index = design_layout->get_control_list().get_index(slot);

    table = make_shared<property_table>(U"grid_property_table", [this, token = weak_ptr<uint8_t>(callback_lifetime)](control_input_event_args_t &event)
    {
        if(!token.expired())
        {
            table_click(event);
        }
    });

    table->set_rect(slot.get_rect());
    static constexpr uint64_t PROPERTY_WIDTH = 264u;
    static constexpr uint64_t VALUE_WIDTH = 220u;
    table->set_column_list({grid_column_t{language.get_text(U"property_name"), PROPERTY_WIDTH, false}, grid_column_t{language.get_text(U"design_property_value_t"), VALUE_WIDTH, false}});
    table->set_read_only(true);
    value_column_width = VALUE_WIDTH;
    auto placeholder = design_layout->get_control_list().remove(slot);
    placeholder->dispose();
    design_layout->get_control_list().insert(index, table);

    while(!design_layout->get_control_list().is_empty())
    {
        get_control_list().add(design_layout->get_control_list().remove(0u));
    }

    design_layout->dispose();

    table->set_data_provider(0u, [this, token = weak_ptr<uint8_t>(callback_lifetime)](uint64_t row, uint64_t column)
    {
        if(token.expired())
        {
            return grid_value_t{u32string{}};
        }

        return read_cell_value(row, column);
    });

    table->on_pointer_down.add([this](control_base &, pointer_event_args_t &event)
    {
        table_pointer_down(event);
    });

    for(auto handler : {&table->on_viewport_changed, &table->on_row_height_changed, &table->on_header_height_changed})
    {
        handler->add([this](control_base &, event_args_t &)
        {
            update_editor_rectangle();
        });
    }

    table->on_column_width_changed.add([this](control_base &, grid_column_event_args_t &event)
    {
        if(!updating_column_width)
        {
            uint64_t column = event.index;
            update_column_width(column);
            update_editor_rectangle();
        }
    });

    set_rect(get_rect());
}

propertygrid::~propertygrid()
{
    callback_lifetime.reset();
    table->on_click.clear();
    table->on_pointer_down.clear();
    table->on_viewport_changed.clear();
    table->on_column_width_changed.clear();
    table->on_row_height_changed.clear();
    table->on_header_height_changed.clear();

    for(auto &entry : row_editor_list)
    {
        if(entry.input)
        {
            disconnect_editor(*entry.input);
        }
    }
}

control *propertygrid::get_row_editor(size_t row) const
{
    return (row < row_editor_list.size()) ? row_editor_list[row].input.get() : nullptr;
}

control *propertygrid::get_edit_control() const
{
    if(!edit_row)
    {
        return nullptr;
    }

    return choice_active ? static_cast<control *>(choice_input.get()) : static_cast<control *>(text_input.get());
}

optional<size_t> propertygrid::get_editor_row(const control &input) const
{
    for(size_t row = 0u;row < row_editor_list.size();row++)
    {
        if(row_editor_list[row].input.get() == &input)
        {
            return row;
        }
    }

    return {};
}

bool propertygrid::get_numeric_text_valid(size_t row, const u32string &text) const
{
    if(row_list.at(row).editor != designer_editor_type_t::number)
    {
        return true;
    }

    size_t offset = 0u;

    if((offset < text.size()) && (text[offset] == U'-'))
    {
        if((row_list.at(row).type == designer_value_type_t::uint32) || (row_list.at(row).type == designer_value_type_t::uint64))
        {
            return false;
        }

        offset++;
    }

    size_t integer_start = offset;

    while((offset < text.size()) && ((text[offset] >= U'0') && (text[offset] <= U'9')))
    {
        offset++;
    }

    if(((offset - integer_start) > 1u) && (text[integer_start] == U'0'))
    {
        return false;
    }

    bool digit = offset > integer_start;

    if((row_list.at(row).type == designer_value_type_t::number) && digit)
    {
        if((offset < text.size()) && (text[offset] == U'.'))
        {
            offset++;
            size_t fraction_start = offset;

            while((offset < text.size()) && ((text[offset] >= U'0') && (text[offset] <= U'9')))
            {
                offset++;
            }

            digit = offset > fraction_start;
        }

        if((digit && (offset < text.size())) && ((text[offset] == U'e') || (text[offset] == U'E')))
        {
            offset++;

            if((offset < text.size()) && ((text[offset] == U'-') || (text[offset] == U'+')))
            {
                offset++;
            }

            while((offset < text.size()) && ((text[offset] >= U'0') && (text[offset] <= U'9')))
            {
                offset++;
            }
        }
    }

    return offset == text.size();
}

void propertygrid::update_error_ui()
{
    bool active = (get_editing() && (error_row == edit_row)) && !edit_error.empty();
    auto input = (active && error_row) ? get_row_editor(*error_row) : nullptr;

    if(auto previous = dynamic_pointer_cast<control>(error_tip_owner.lock()); (previous && (previous.get() != input)) && !previous->get_disposed())
    {
        previous->set_tooltip_text({});
    }

    error_tip_owner.reset();

    if(input)
    {
        input->set_tooltip_text(edit_error);
        error_tip_owner = input->weak_from_this();
    }

    invalidate();
}

bool propertygrid::validate_editor_text(textbox &input, const u32string &text)
{
    if(configuring)
    {
        return true;
    }

    auto row = get_editor_row(input);

    if(!row)
    {
        return true;
    }

    if(get_numeric_text_valid(*row, text))
    {
        if(error_row == row)
        {
            error_row.reset();
            update_error_ui();
        }

        return true;
    }

    edit_error = language.get_text(U"designer_number");
    error_row = row;
    update_error_ui();
    grid_cell_event_args_t event{{}, 0u, 0u, edit_error};
    on_edit_failed.call(*this, event);
    return false;
}

void propertygrid::editor_focus_in(control &input)
{
    if(!configuring && (dynamic_cast<button *>(&input) == nullptr))
    {
        auto row = get_editor_row(input);

        if(row)
        {
            select_on_click = row;
            request_editor(row);
        }
    }
}

void propertygrid::editor_click(control &input)
{
    auto row = get_editor_row(input);

    if(!row)
    {
        return;
    }

    table->select_cell(static_cast<uint64_t>(*row), VALUE_COLUMN);

    if(auto text = dynamic_cast<textbox *>(&input); text && (select_on_click == row))
    {
        text->select(0u, static_cast<uint64_t>(text->get_text().size()));
    }

    select_on_click.reset();

    if(auto checked = dynamic_cast<checked_dropdown *>(&input); checked && !checked->get_dropped_down())
    {
        request_editor({});
        return;
    }

    if(get_is_action_row(*row))
    {
        request_editor(row);
    }
}

void propertygrid::configure_row_editor(size_t row, control &input)
{
    bool previous_configuring = configuring;
    configuring = true;
    const auto &item = row_list[row];

    if(auto text = dynamic_cast<textbox *>(&input))
    {
        text->set_text(item.mixed ? u32string{} : grid::get_value_text(read_cell_value(static_cast<uint64_t>(row), VALUE_COLUMN)));
        text->select(0u, 0u);
        text->set_font(table->get_font());
    }
    else if(auto choice = dynamic_cast<combobox *>(&input))
    {
        vector<u32string> text_list;

        for(const auto &value : item.choice_list)
        {
            text_list.push_back(grid::get_value_text(value));
        }

        choice->get_item_list().assign(text_list);
        choice->set_font(table->get_font());

        if(auto checked = dynamic_cast<checked_dropdown *>(choice))
        {
            vector<u32string> checked_list;

            for(const auto &value : get_raw_value(item))
            {
                checked_list.push_back(form_designer_support::convert_str_to_u32str(value.get<string>()));
            }

            checked->set_checked_list(checked_list);
        }
        else
        {
            auto current_value = grid::get_value_text(read_cell_value(static_cast<uint64_t>(row), VALUE_COLUMN));
            auto found = ranges::find(text_list, current_value);
            choice->set_selected_index((item.mixed || (found == text_list.end())) ? int64_t{-1} : static_cast<int64_t>(distance(text_list.begin(), found)));
        }
    }
    else if(auto action = dynamic_cast<button *>(&input))
    {
        action->set_text(((item.editor == designer_editor_type_t::icon) || (item.action == U"choose_image")) ? u32string{U"..."} : grid::get_value_text(read_cell_value(static_cast<uint64_t>(row), VALUE_COLUMN)));
        action->set_font(table->get_font());
    }

    configuring = previous_configuring;
}

void propertygrid::disconnect_editor(control &input)
{
    input.on_focus_in.clear();
    input.on_focus_out.clear();
    input.on_click.clear();
    input.on_key_down.clear();
    input.on_scroll.clear();

    if(auto choice = dynamic_cast<combobox *>(&input))
    {
        choice->on_selected_index_changed.clear();
    }
}

void propertygrid::rebuild_editor_list()
{
    auto previous = move(row_editor_list);
    row_editor_list.clear();
    row_editor_list.reserve(row_list.size());

    for(size_t row = 0u;row < row_list.size();row++)
    {
        const auto &item = row_list[row];
        bool action = get_is_action_row(row);
        bool choice = ((item.editor == designer_editor_type_t::boolean) || (item.editor == designer_editor_type_t::choice)) || (item.editor == designer_editor_type_t::multi_choice);
        shared_ptr<control> input;

        if(!item.read_only)
        {
            auto found = ranges::find_if(previous, [&](const row_editor_t &entry)
            {
                bool type_matches = action ? (dynamic_cast<button *>(entry.input.get()) != nullptr) : (choice ? ((dynamic_cast<combobox *>(entry.input.get()) != nullptr) && (item.multi_choice == (dynamic_cast<checked_dropdown *>(entry.input.get()) != nullptr))) : (dynamic_cast<textbox *>(entry.input.get()) != nullptr));
                return ((entry.name == item.name) && (entry.field == item.field)) && type_matches;
            });

            if(found != previous.end())
            {
                input = move(found->input);
            }
            else
            {
                const u32string PROPERTY_TYPE = action ? U"button" : ((item.multi_choice || choice) ? U"combobox" : U"textbox");
                auto name = (PROPERTY_TYPE + U"_property_value_") + form_designer_support::convert_str_to_u32str((to_string(source_revision) + "_") + to_string(row));

                if(action)
                {
                    input = make_shared<button>(name);
                }
                else if(item.multi_choice)
                {
                    input = make_shared<checked_dropdown>(name);
                }
                else if(choice)
                {
                    input = make_shared<combobox>(name);
                }
                else
                {
                    input = make_shared<property_textbox>(name, [this, token = weak_ptr<uint8_t>(callback_lifetime)](textbox &source, const u32string &value)
                    {
                        return !token.expired() && validate_editor_text(source, value);
                    });
                }

                input->on_focus_in.add([this](control_base &source, event_args_t &)
                {
                    editor_focus_in(static_cast<control &>(source));
                });

                input->on_focus_out.add([this](control_base &source, event_args_t &)
                {
                    if(get_edit_control() == &source)
                    {
                        finish_editor();
                    }
                });

                input->on_click.add([this](control_base &source, event_args_t &)
                {
                    editor_click(static_cast<control &>(source));
                });

                input->on_key_down.add([this](control_base &, key_event_args_t &event)
                {
                    editor_key_down(event);
                });

                input->on_scroll.add([this](control_base &, scroll_event_args_t &event)
                {
                    control_input_event_args_t input;
                    input.type = control_input_type_t::scroll;
                    input.hand = event.hand;
                    input.horizontal = event.delta_x != 0.0;
                    input.steps = static_cast<int64_t>(input.horizontal ? event.delta_x : event.delta_y);
                    table->process_input(input);
                });

                if(auto combo = dynamic_cast<combobox *>(input.get()); combo && (dynamic_cast<checked_dropdown *>(input.get()) == nullptr))
                {
                    combo->on_selected_index_changed.add([this](control_base &source, event_args_t &)
                    {
                        if((!configuring && get_editing()) && (get_edit_control() == &source))
                        {
                            if(commit_editor())
                            {
                                close_editor();
                                table->focus();
                            }
                        }
                    });
                }

                get_control_list().add(input);
            }

            if(get_edit_control() != input.get())
            {
                configure_row_editor(row, *input);
            }
        }

        row_editor_list.push_back({item.name, item.field, move(input)});
    }

    for(auto &entry : previous)
    {
        if(entry.input)
        {
            disconnect_editor(*entry.input);
            get_control_list().remove(*entry.input);
        }
    }

    editor_refresh_pending = false;
    update_editor_rectangle();
}

grid &propertygrid::get_table()
{
    return *table;
}

const grid &propertygrid::get_table() const
{
    return *table;
}

bool propertygrid::get_editing() const
{
    return (edit_row.has_value() && (edit_revision == source_revision)) && !cancel_requested;
}

const u32string &propertygrid::get_edit_error() const
{
    return edit_error;
}

uint64_t propertygrid::get_scrollbar_width(uint64_t height) const
{
    uint64_t body_height = height - min(height, table->get_header_height());
    uint64_t visible_count = max(uint64_t{1u}, body_height / table->get_row_height());
    return (table->get_row_count() > visible_count) ? convert_to_design_coordinate(render_style::SCROLLBAR_WIDTH) : uint64_t{0u};
}

uint64_t propertygrid::get_minimum_width(uint64_t height) const
{
    return (value_column_width + MINIMUM_COLUMN_WIDTH) + get_scrollbar_width(height);
}

void propertygrid::update_column_width(optional<uint64_t> changed_column)
{
    if(updating_column_width || (table->get_column_list().size() != 2u))
    {
        return;
    }

    updating_column_width = true;

    try
    {
        uint64_t width = get_rect().width;
        uint64_t scrollbar = get_scrollbar_width(get_rect().height);
        uint64_t available = max(MINIMUM_COLUMN_WIDTH * uint64_t{2u}, width - min(width, scrollbar));

        if(changed_column)
        {
            const auto &column_list = table->get_column_list();

            if((*changed_column) == PROPERTY_COLUMN)
            {
                value_column_width = available - clamp(column_list[PROPERTY_COLUMN].width, MINIMUM_COLUMN_WIDTH, available - MINIMUM_COLUMN_WIDTH);
            }
            else if((*changed_column) == VALUE_COLUMN)
            {
                value_column_width = clamp(column_list[VALUE_COLUMN].width, MINIMUM_COLUMN_WIDTH, available - MINIMUM_COLUMN_WIDTH);
            }
        }

        uint64_t second = min(value_column_width, available - MINIMUM_COLUMN_WIDTH);
        uint64_t first = available - second;

        if(table->get_column_list()[PROPERTY_COLUMN].width != first)
        {
            table->set_column_width(PROPERTY_COLUMN, first);
        }

        if(table->get_column_list()[VALUE_COLUMN].width != second)
        {
            table->set_column_width(VALUE_COLUMN, second);
        }

        table->set_horizontal_scroll_offset(uint64_t{0u});
    }
    catch(...)
    {
        updating_column_width = false;
        throw;
    }

    updating_column_width = false;
}

void propertygrid::render_overlay(render_context &context) const
{
    container_control::render_overlay(context);
    auto rectangle = context.get_rectangle(*table);
    double right = (rectangle.left + rectangle.width) - (table->get_vertical_scrollbar_visible() ? render_style::SCROLLBAR_WIDTH : 0.0);
    render_rectangle_t viewport{rectangle.left, rectangle.top + static_cast<double>(table->get_header_height()), max(0.0, right - rectangle.left), max(0.0, rectangle.height - static_cast<double>(table->get_header_height()))};
    context.push_clip(viewport);

    for(size_t row = 0u;row < row_list.size();row++)
    {
        if(!get_is_color_row(row))
        {
            continue;
        }

        auto cell = table->get_cell_rectangle(static_cast<uint64_t>(row), VALUE_COLUMN);

        if(((cell.top + cell.height) <= static_cast<double>(table->get_header_height())) || (cell.top >= rectangle.height))
        {
            continue;
        }

        double size = min(COLOR_SWATCH_SIZE, max(0.0, cell.height - (COLOR_SWATCH_PADDING * 2.0)));
        double left = (rectangle.left + cell.left) + COLOR_SWATCH_PADDING;
        double top = (rectangle.top + cell.top) + ((cell.height - size) * 0.5);
        context.fill({rectangle.left + cell.left, rectangle.top + cell.top, min(COLOR_CELL_RESERVE, cell.width), cell.height}, table->get_background_color());
        context.push_clip({left, top, size, size});

        for(double y = 0.0;y < size;y += COLOR_CHECKER_SIZE)
        {
            for(double x = 0.0;x < size;x += COLOR_CHECKER_SIZE)
            {
                bool alternate = ((static_cast<size_t>(x / COLOR_CHECKER_SIZE) + static_cast<size_t>(y / COLOR_CHECKER_SIZE)) % size_t{2u}) != 0u;
                context.fill({left + x, top + y, COLOR_CHECKER_SIZE, COLOR_CHECKER_SIZE}, alternate ? COLOR_CHECKER_DARK : COLOR_CHECKER_LIGHT);
            }
        }

        if(!row_list[row].mixed)
        {
            context.fill({left, top, size, size}, get<uint32_t>(row_list[row].value));
        }

        context.pop_clip();
        context.outline({left, top, size, size}, render_style::NORMAL_OUTLINE_COLOR);
    }

    for(uint64_t row = table->get_scroll_offset();row < table->get_row_count();row++)
    {
        auto first = table->get_cell_rectangle(row, PROPERTY_COLUMN);

        if(first.top >= rectangle.height)
        {
            break;
        }

        for(uint64_t column : {PROPERTY_COLUMN, VALUE_COLUMN})
        {
            auto cell = table->get_cell_rectangle(row, column);
            cell.left += rectangle.left;
            cell.top += rectangle.top;
            context.outline(cell, render_style::ITEM_LIST_OUTLINE_COLOR);
        }
    }

    if((get_editing() && (error_row == edit_row)) && !edit_error.empty())
    {
        if(auto input = get_edit_control())
        {
            auto area = context.get_rectangle(*input);
            context.push_clip(area);
            context.outline(area, ERROR_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
            context.pop_clip();
        }
    }

    context.pop_clip();
}

void propertygrid::set_rect(const rectangle_t &value)
{
    container_control::set_rect(value);
    table->set_rect({0u, 0u, value.width, value.height});
    update_column_width();
    update_editor_rectangle();
}

void propertygrid::update_editor_rectangle()
{
    if(updating_rectangle || editor_refresh_pending)
    {
        return;
    }

    update_column_width();
    updating_rectangle = true;
    bool active_hidden = false;
    double right_limit = static_cast<double>(get_rect().width) - (table->get_vertical_scrollbar_visible() ? render_style::SCROLLBAR_WIDTH : 0.0);
    double bottom_limit = static_cast<double>(get_rect().height) - (table->get_horizontal_scrollbar_visible() ? render_style::SCROLLBAR_WIDTH : 0.0);

    for(size_t row = 0u;row < row_editor_list.size();row++)
    {
        auto input = row_editor_list[row].input;

        if(!input)
        {
            continue;
        }

        auto cell = table->get_cell_rectangle(static_cast<uint64_t>(row), VALUE_COLUMN);
        double left = max(0.0, cell.left + (get_is_color_row(row) ? COLOR_CELL_RESERVE : 0.0));
        double top = max(static_cast<double>(table->get_header_height()), cell.top);
        double right = min(right_limit, cell.left + cell.width);
        double bottom = min(bottom_limit, cell.top + cell.height);
        bool row_visible = (right > left) && (bottom > top);

        if(row_visible)
        {
            input->set_rect({convert_to_design_coordinate(left), convert_to_design_coordinate(top), convert_to_design_coordinate(right - left), convert_to_design_coordinate(bottom - top)});
            input->show();
        }
        else if(get_edit_control() == input.get())
        {
            input->set_rect({0u, table->get_header_height(), 0u, 0u});
            active_hidden = true;
        }
        else
        {
            input->hide();
        }
    }

    updating_rectangle = false;

    if(active_hidden)
    {
        request_editor({});
    }
}

void propertygrid::table_click(control_input_event_args_t &event)
{
    if(!event.has_local_position || !event.has_local_position)
    {
        return;
    }

    auto cell = table->get_cell_at(event.x, event.y);

    if(cell && (cell->column == VALUE_COLUMN))
    {
        request_editor(static_cast<size_t>(cell->row));
    }
    else
    {
        request_editor({});
    }
}

void propertygrid::table_pointer_down(pointer_event_args_t &event)
{
    auto rectangle = table->get_absolute_rectangle();
    double left = event.left - static_cast<double>(rectangle.left);
    double top = event.top - static_cast<double>(rectangle.top);
    auto cell = table->get_cell_at(left, top);

    if(!cell || (cell->column == PROPERTY_COLUMN))
    {
        if(cell)
        {
            table->select_cell(cell->row, PROPERTY_COLUMN);
        }

        request_editor({});
    }
}

bool propertygrid::get_is_color_row(size_t row) const
{
    const auto &item = row_list.at(row);
    return item.field.empty() && (item.editor == designer_editor_type_t::color);
}

bool propertygrid::get_is_action_row(size_t row) const
{
    auto editor = row_list.at(row).editor;
    return (((editor == designer_editor_type_t::color) || (editor == designer_editor_type_t::font)) || ((editor == designer_editor_type_t::image) || (editor == designer_editor_type_t::icon))) || (editor == designer_editor_type_t::collection);
}

window *propertygrid::get_owner_window() const
{
    for(auto current = get_parent();current != nullptr;current = current->get_parent())
    {
        if(auto candidate = dynamic_cast<window *>(current))
        {
            return candidate;
        }
    }

    return nullptr;
}

void propertygrid::apply_action_value(const u32string &name, design_property_value_t value, const string &field, uint64_t revision, const writer_t &callback)
{
    if((source_revision != revision) || !callback)
    {
        return;
    }

    u32string error;
    bool accepted = false;

    try
    {
        accepted = callback(name, value, field, error);
    }
    catch(const exception &failure)
    {
        error = form_designer_support::convert_str_to_u32str(get_error_message(failure));
    }

    if(accepted)
    {
        if(source_revision == revision)
        {
            for(auto &entry : row_list)
            {
                if(entry.name == name)
                {
                    entry.value = value;
                    entry.mixed = false;
                }
            }

            table->refresh_data();
            editor_refresh_pending = true;
            rebuild_editor_list();
        }
    }
    else
    {
        edit_error = move(error);
        grid_cell_event_args_t failure{{}, 0u, 0u, edit_error};
        on_edit_failed.call(*this, failure);
    }
}

void propertygrid::open_image_picker(size_t row)
{
    if(!writer || (row >= row_list.size()))
    {
        return;
    }

    auto owner = get_owner_window();

    if(owner == nullptr)
    {
        return;
    }

    auto item = row_list[row];
    bool icon = item.editor == designer_editor_type_t::icon;
    auto dialog = make_shared<designer_image_dialog>(icon ? U"property_icon" : U"property_image");
    dialog->set_mode(icon ? designer_image_dialog_mode_t::icon : designer_image_dialog_mode_t::image);
    dialog->set_encoded_data(get<u32string>(item.value));
    dialog->set_physical_scale(owner->get_physical_scale());
    uint64_t revision = source_revision;
    auto callback = writer;

    if((dialog->show_dialog(*owner) == easyvrui::dialog_result_t::ok) && (source_revision == revision))
    {
        apply_action_value(item.name, dialog->get_encoded_data(), item.field, revision, callback);
    }
}

void propertygrid::open_font_picker(size_t row)
{
    if(((font_picker_open || !writer) || (row >= row_list.size())) || !holds_alternative<font_t>(row_list[row].value))
    {
        return;
    }

    auto owner = get_owner_window();

    if(owner == nullptr)
    {
        return;
    }

    auto retained = dynamic_pointer_cast<propertygrid>(shared_from_this());
    auto window_owner = dynamic_pointer_cast<window>(owner->shared_from_this());
    auto item = row_list[row];
    auto callback = writer;
    uint64_t revision = source_revision;
    font_t initial = get<font_t>(item.value);
    font_t fallback = holds_alternative<font_t>(item.default_value) ? get<font_t>(item.default_value) : font_t{};
    const vector<pair<font_t, font_t>> FONT_CANDIDATE_LIST{{initial, fallback}, {initial, font_t{}}, {fallback, fallback}, {font_t{}, font_t{}}};
    font_picker_open = true;

    try
    {
        optional<font_t> selected;
        exception_ptr failure;

        for(const auto &[font_value, default_font] : FONT_CANDIDATE_LIST)
        {
            try
            {
                selected = font_dialog(font_value, {}, default_font, window_owner.get());
                failure = {};
                break;
            }
            catch(const engine_error &error)
            {
                if(error.get_key() != error_key_t::font_family_invalid)
                {
                    throw;
                }

                failure = current_exception();
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }

        retained->font_picker_open = false;

        if((selected && !retained->get_disposed()) && (!window_owner->get_closed() && !window_owner->get_disposed()))
        {
            retained->apply_action_value(item.name, *selected, item.field, revision, callback);
        }
    }
    catch(...)
    {
        retained->font_picker_open = false;
        throw;
    }
}

void propertygrid::open_color_picker(size_t row)
{
    if((color_picker_open || !writer) || (row >= row_list.size()))
    {
        return;
    }

    auto owner = get_owner_window();

    if(owner == nullptr)
    {
        return;
    }

    auto retained = dynamic_pointer_cast<propertygrid>(shared_from_this());
    auto window_owner = dynamic_pointer_cast<window>(owner->shared_from_this());
    auto item = row_list[row];
    uint64_t revision = source_revision;
    auto callback = writer;
    optional<uint32_t> default_color;

    if(holds_alternative<uint32_t>(item.default_value))
    {
        default_color = get<uint32_t>(item.default_value);
    }

    color_picker_open = true;

    try
    {
        uint32_t color = get<uint32_t>(item.value);
        auto selected = color_dialog(color, {}, default_color.value_or(color), window_owner.get());
        retained->color_picker_open = false;

        if((selected && !retained->get_disposed()) && (!window_owner->get_closed() && !window_owner->get_disposed()))
        {
            retained->apply_action_value(item.name, *selected, item.field, revision, callback);
        }
    }
    catch(...)
    {
        retained->color_picker_open = false;
        throw;
    }
}

void propertygrid::activate_editor(size_t row)
{
    if((row >= row_list.size()) || row_list[row].read_only)
    {
        return;
    }

    const auto &item = row_list[row];

    if((item.editor == designer_editor_type_t::icon) || (item.editor == designer_editor_type_t::image))
    {
        open_image_picker(row);
        return;
    }

    if(item.editor == designer_editor_type_t::font)
    {
        open_font_picker(row);
        return;
    }

    if(item.editor == designer_editor_type_t::collection)
    {
        auto command = item.action;
        property_action_event_args_t requested{move(command)};
        on_action_requested.call(*this, requested);
        return;
    }

    if(!writer)
    {
        return;
    }

    if(get_is_color_row(row))
    {
        open_color_picker(row);
        return;
    }

    auto input = get_row_editor(row);

    if(input == nullptr)
    {
        return;
    }

    edit_row = row;
    edit_revision = source_revision;
    edit_writer = writer;
    cancel_requested = false;
    choice_input = dynamic_pointer_cast<combobox>(row_editor_list[row].input);
    text_input = dynamic_pointer_cast<textbox>(row_editor_list[row].input);
    choice_active = choice_input != nullptr;

    if(!input->get_focused())
    {
        input->focus();
    }
}

void propertygrid::request_editor(optional<size_t> row)
{
    pending_row = row;

    if(edit_row)
    {
        auto &input = choice_active ? static_cast<control &>(*choice_input) : static_cast<control &>(*text_input);

        if((row == edit_row) && get_editing())
        {
            pending_row.reset();

            if(choice_active)
            {
                choice_input->focus();
            }
            else
            {
                text_input->select(0u, static_cast<uint64_t>(text_input->get_text().size()));
                text_input->focus();
            }

            return;
        }

        if(input.get_focused())
        {
            auto next = row ? get_row_editor(*row) : nullptr;

            if(next && (dynamic_cast<button *>(next) == nullptr))
            {
                next->focus();
            }
            else
            {
                table->focus();
            }

            return;
        }

        finish_editor();
        return;
    }

    pending_row.reset();

    if(row)
    {
        activate_editor(*row);
    }
}

bool propertygrid::commit_editor()
{
    if(!get_editing())
    {
        return true;
    }

    grid_value_t value;

    if(choice_active)
    {
        if(auto checked = dynamic_cast<checked_dropdown *>(choice_input.get()))
        {
            nlohmann::json selection = nlohmann::json::array();

            for(const auto &item : checked->get_checked_list())
            {
                selection.push_back(form_designer_support::convert_u32str_to_str(item));
            }

            value = form_designer_support::convert_str_to_u32str(selection.dump());
        }
        else
        {
            int64_t index = choice_input->get_selected_index();

            if(index < 0)
            {
                return true;
            }

            value = row_list[*edit_row].choice_list.at(static_cast<size_t>(index));
        }
    }
    else
    {
        value = text_input->get_text();
    }

    edit_error.clear();
    error_row.reset();

    if(!write_cell_value(*edit_row, value, edit_error))
    {
        error_row = edit_row;
        update_error_ui();
        grid_cell_event_args_t event{{}, 0u, 0u, edit_error};
        on_edit_failed.call(*this, event);
        return false;
    }

    table->refresh_data();
    update_error_ui();
    return true;
}

void propertygrid::finish_editor()
{
    if(finishing)
    {
        return;
    }

    finishing = true;
    auto next = pending_row;
    auto previous_source = source_id_list;
    uint64_t revision = source_revision;
    optional<pair<u32string, string>> next_property;

    if(next && ((*next) < row_list.size()))
    {
        next_property = pair{row_list[*next].name, row_list[*next].field};
    }

    pending_row.reset();

    if(edit_row)
    {
        commit_editor();
    }

    close_editor();
    finishing = false;

    if(next_property && ((revision == source_revision) || (!previous_source.empty() && (previous_source == source_id_list))))
    {
        auto found = ranges::find_if(row_list, [&next_property](const row_t &item)
        {
            return (item.name == next_property->first) && (item.field == next_property->second);
        });

        if(found != row_list.end())
        {
            activate_editor(static_cast<size_t>(distance(row_list.begin(), found)));
        }
    }
}

void propertygrid::close_editor()
{
    auto row = edit_row;
    edit_row.reset();
    error_row.reset();
    update_error_ui();
    edit_writer = {};
    cancel_requested = false;

    if(choice_input)
    {
        choice_input->set_dropped_down(false);
    }

    if(text_input)
    {
        text_input->select(0u, 0u);
    }

    text_input.reset();
    choice_input.reset();
    choice_active = false;

    if(editor_refresh_pending)
    {
        rebuild_editor_list();
    }
    else if(row && ((*row) < row_editor_list.size()))
    {
        auto input = row_editor_list[*row].input;

        if(input)
        {
            configure_row_editor(*row, *input);
        }

        update_editor_rectangle();
    }
}

void propertygrid::editor_key_down(key_event_args_t &event)
{
    auto key = event.key;
    bool checked = choice_input && (dynamic_cast<checked_dropdown *>(choice_input.get()) != nullptr);

    if((key == U"Escape") || ((!choice_active || checked) && (key == U"Enter")))
    {
        event.handled = true;
        cancel_requested = key == U"Escape";
        request_editor({});
    }
}

void propertygrid::set_source(const vector<designer_property_t> &property_list, function<bool(const u32string &, design_property_value_t, const string &, u32string &)> callback, const vector<uint64_t> &source_list)
{
    auto previous = move(row_list);
    row_list = {};

    try
    {
        for(const auto &item : property_list)
        {
            add_property(item);
        }
    }
    catch(...)
    {
        row_list = move(previous);
        throw;
    }

    writer = move(callback);

    if((row_list == previous) && (source_list == source_id_list))
    {
        return;
    }

    bool same_source = !source_list.empty() && (source_list == source_id_list);
    bool preserve_editor = false;
    optional<size_t> retained_row;

    if((same_source && !finishing) && (edit_row && ((*edit_row) < previous.size())))
    {
        const auto &active = previous[*edit_row];

        auto found = ranges::find_if(row_list, [&active](const row_t &item)
        {
            return (((item.name == active.name) && (item.field == active.field)) && ((item.type == active.type) && (item.editor == active.editor))) && ((!item.read_only && (item.choice_list == active.choice_list)) && ((item.action == active.action) && (item.multi_choice == active.multi_choice)));
        });

        if(found != row_list.end())
        {
            retained_row = static_cast<size_t>(distance(row_list.begin(), found));
            preserve_editor = true;
        }
    }

    source_revision++;

    if(!preserve_editor)
    {
        pending_row.reset();
    }

    source_id_list = source_list;
    editor_refresh_pending = true;
    table->set_row_count(static_cast<uint64_t>(row_list.size()));
    table->refresh_data();

    if(preserve_editor)
    {
        edit_row = retained_row;
        edit_revision = source_revision;
        edit_writer = writer;
        rebuild_editor_list();
    }
    else if(edit_row)
    {
        if(!finishing)
        {
            request_editor({});
        }
    }
    else
    {
        rebuild_editor_list();
    }
}