#include "grid.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/common/require.h"
#include "common/value_validation.h"
#include "text_editor.h"
#include "scrollpanel.h"
#include "common/numeric_math.h"
#include "common/keyboard_key.h"
#include "common/text_encoding.h"
#include "core/ui_runtime.h"
#include "client/connection.h"
#include "serialization/protocol_key.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    class grid::implementation
    {
        public:
            enum class drag_mode_t
            {
                none,
                vertical,
                horizontal,
                column
            };

            static constexpr double SCROLLBAR_WIDTH = render_style::SCROLLBAR_WIDTH;
            static constexpr double MINIMUM_THUMB_SIZE = 24.0;
            static constexpr double COLUMN_RESIZE_MARGIN = 4.0;
            static constexpr uint64_t MINIMUM_COLUMN_WIDTH = 1u;
            static constexpr double ICON_PADDING = 4.0;
            static constexpr double CHOICE_MINIMUM_WIDTH = 160.0;
            static constexpr chrono::milliseconds DOUBLE_CLICK_INTERVAL{400};
            vector<grid_column_t> column_list;
            vector<uint64_t> column_offset{0u};
            vector<vector<grid_value_t>> row_list;
            uint64_t row_count = 0u;
            uint64_t model_generation = 0u;
            uint64_t edit_generation = 0u;
            uint64_t row_height = 30u;
            uint64_t header_height = 32u;
            uint64_t scroll_offset = 0u;
            uint64_t horizontal_offset = 0u;
            grid_selection_mode_t selection_mode = grid_selection_mode_t::cell;
            bool multi_select = false;
            bool read_only = false;
            bool horizontal_scrollbar_enabled = true;
            bool ctrl = false;
            bool shift = false;
            vector<grid_cell_t> selection;
            optional<grid_cell_t> active;
            optional<grid_cell_t> anchor;
            optional<grid_cell_t> hover;
            optional<grid_cell_t> pressed;
            optional<grid_cell_t> last_click;
            int64_t header_hover = -1;
            int64_t header_pressed = -1;
            chrono::steady_clock::time_point last_click_time{};
            value_provider_t reader;
            value_writer_t writer;
            cell_renderer_t renderer;
            edit_validator_t validator;
            optional<grid_cell_t> edit_cell;
            optional<grid_cell_t> pending_cell;
            bool pending_extend = false;
            bool pending_toggle = false;
            optional<grid_cell_t> choice_cell;
            vector<grid_value_t> choice_list;
            size_t choice_offset = 0u;
            int64_t choice_hover = -1;
            grid_value_t old_value = u32string{};
            u32string edit_text;
            u32string edit_error;
            text_editor editor;
            drag_mode_t drag_mode = drag_mode_t::none;
            double drag_start = 0.0;
            double drag_thumb_start = 0.0;
            uint64_t drag_column = 0u;
            uint64_t drag_column_width = 0u;
            explicit implementation(grid &owner) : editor(owner, [this]() -> const u32string &
            {
                return edit_text;
            },

            [&owner](const u32string &value)
            {
                owner.set_user_edit_text(value);

            })
            {
            }

            auto create_selection_notification(grid &owner, const vector<grid_cell_t> &previous, int64_t previous_index) const
            {
                int64_t next_index = owner.get_selected_index();
                bool changed = (previous != selection) || (previous_index != next_index);

                return [&owner, previous_index, next_index, changed]()
                {
                    owner.notify_property_changed(U"selected_index", previous_index, next_index);

                    if(changed)
                    {
                        owner.invalidate();
                        event_args_t event;
                        owner.on_selection_changed.call(owner, event);
                    }
                };
            }

            bool can_edit_cell(const grid &owner, uint64_t row, uint64_t column) const
            {
                return (((!read_only && !owner.get_disposed()) && (owner.get_enabled() && owner.get_visible())) && ((row < row_count) && (column < static_cast<uint64_t>(column_list.size())))) && column_list[static_cast<size_t>(column)].editable;
            }

            void cancel_current_edit(grid &owner)
            {
                edit_generation++;

                if(edit_cell)
                {
                    auto cell = *edit_cell;
                    auto old = old_value;
                    edit_cell.reset();
                    editor.set_viewport_override(nullopt);
                    edit_error.clear();
                    owner.invalidate();
                    owner.refresh_editor_focus(false);
                    owner.emit_cell_event(owner.on_edit_cancelled, cell);
                }
            }
    };

    grid::grid(const u32string &name) : grid(name, U"grid")
    {
    }

    grid::grid(const u32string &name, const u32string &type) : selection_control(name, type), state(make_unique<implementation>(*this))
    {
        set_background_color(render_style::INPUT_BACKGROUND_COLOR);
        initialize_text_editor(state->editor);
    }

    grid::~grid() = default;

    bool grid::is_focusable() const
    {
        return true;
    }

    grid::layout_t grid::get_layout() const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        layout_t result;
        result.width = max(0.0, rectangle.width);
        result.height = max(0.0, rectangle.height);
        result.header = min(result.height, static_cast<double>(state->header_height));

        for(size_t pass = 0u;pass < 3u;pass++)
        {
            result.body_width = max(0.0, result.width - (result.vertical ? implementation::SCROLLBAR_WIDTH : 0.0));
            result.horizontal = state->horizontal_scrollbar_enabled && (static_cast<double>(state->column_offset.back()) > result.body_width);
            result.body_height = max(0.0, (result.height - result.header) - (result.horizontal ? implementation::SCROLLBAR_WIDTH : 0.0));
            result.visible_row_count = max(uint64_t{1u}, static_cast<uint64_t>(min(result.body_height / static_cast<double>(state->row_height), static_cast<double>(numeric_limits<int64_t>::max()))));
            result.vertical = state->row_count > result.visible_row_count;
        }

        result.body_width = max(0.0, result.width - (result.vertical ? implementation::SCROLLBAR_WIDTH : 0.0));
        result.maximum_row_offset = state->row_count - min(state->row_count, result.visible_row_count);
        double overflow = max(0.0, static_cast<double>(state->column_offset.back()) - result.body_width);
        result.maximum_column_offset = state->horizontal_scrollbar_enabled ? static_cast<uint64_t>(min(ceil(overflow), static_cast<double>(numeric_limits<int64_t>::max()))) : uint64_t{0u};
        return result;
    }

    void grid::rebuild_column_offset()
    {
        vector<uint64_t> offset{0u};

        for(const auto &column : state->column_list)
        {
            REQUIRE((column.width > 0u) && (column.width <= (static_cast<uint64_t>(numeric_limits<int64_t>::max()) - offset.back())), error_key_t::positive_rect_required);
            offset.push_back(offset.back() + column.width);
        }

        state->column_offset = move(offset);
    }

    void grid::clamp_view()
    {
        auto retained_owner = get_retained_owner();
        auto layout = get_layout();
        uint64_t previous_vertical = state->scroll_offset;
        uint64_t previous_horizontal = state->horizontal_offset;
        state->scroll_offset = min(state->scroll_offset, layout.maximum_row_offset);
        state->horizontal_offset = min(state->horizontal_offset, layout.maximum_column_offset);
        uint64_t next_vertical = state->scroll_offset;
        uint64_t next_horizontal = state->horizontal_offset;

        if(previous_vertical != next_vertical)
        {
            notify_viewport_changed();
        }

        if(previous_horizontal != next_horizontal)
        {
            notify_viewport_changed();
        }
    }

    void grid::set_horizontal_scrollbar_enabled(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(state->horizontal_scrollbar_enabled == value)
        {
            return;
        }

        auto previous_value = state->horizontal_scrollbar_enabled;
        state->horizontal_scrollbar_enabled = value;
        clamp_view();
        invalidate();
        notify_property_changed(U"horizontal_scrollbar_enabled", previous_value, value);
    }

    const vector<grid_column_t> &grid::get_column_list() const
    {
        return state->column_list;
    }

    void grid::set_column_list(vector<grid_column_t> value)
    {
        auto retained_owner = get_retained_owner();
        uint64_t total = 0u;

        for(const auto &column : value)
        {
            REQUIRE((column.width > 0u) && (column.width <= (static_cast<uint64_t>(numeric_limits<int64_t>::max()) - total)), error_key_t::positive_rect_required);
            total += column.width;
        }

        auto previous_selection = state->selection;
        int64_t previous_selected = get_selected_index();
        cancel_edit();
        end_scrollbar_drag();
        state->column_list = move(value);
        rebuild_column_offset();
        state->model_generation++;
        state->hover.reset();
        state->pressed.reset();
        state->header_hover = -1;
        state->header_pressed = -1;

        erase_if(state->selection, [this](const grid_cell_t &cell)
        {
            return (state->selection_mode == grid_selection_mode_t::cell) && (cell.column >= static_cast<uint64_t>(state->column_list.size()));
        });

        if(state->active && ((state->selection_mode == grid_selection_mode_t::cell) && (state->active->column >= static_cast<uint64_t>(state->column_list.size()))))
        {
            state->active.reset();
        }

        if(state->anchor && ((state->selection_mode == grid_selection_mode_t::cell) && (state->anchor->column >= static_cast<uint64_t>(state->column_list.size()))))
        {
            state->anchor.reset();
        }

        auto notify_selection = state->create_selection_notification(*this, previous_selection, previous_selected);
        clamp_view();
        invalidate();
        event_args_t event;
        on_column_list_changed.call(*this, event);
        notify_selection();
    }

    uint64_t grid::get_row_count() const
    {
        return state->row_count;
    }

    void grid::set_row_count(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE(value <= static_cast<uint64_t>(numeric_limits<int64_t>::max()), error_key_t::selected_item_index_out_of_range);
        uint64_t previous_row_count = state->row_count;
        auto previous_selection = state->selection;
        int64_t previous_selected = get_selected_index();
        cancel_edit();

        if(!state->reader)
        {
            state->row_list.resize(static_cast<size_t>(value));
        }

        state->row_count = value;
        state->model_generation++;

        erase_if(state->selection, [value](const grid_cell_t &cell)
        {
            return cell.row >= value;
        });

        if(state->active && (state->active->row >= value))
        {
            state->active.reset();
        }

        if(state->anchor && (state->anchor->row >= value))
        {
            state->anchor.reset();
        }

        state->hover.reset();
        state->pressed.reset();
        state->last_click.reset();
        auto notify_selection = state->create_selection_notification(*this, previous_selection, previous_selected);
        clamp_view();
        invalidate();
        notify_property_changed(U"row_count", previous_row_count, value);
        notify_selection();
    }

    void grid::remap_row_selection(uint64_t row_count, const function<optional<uint64_t>(uint64_t)> &mapper)
    {
        auto remap = [&](optional<grid_cell_t> cell) -> optional<grid_cell_t>
        {
            if(!cell)
            {
                return nullopt;
            }

            auto row = mapper(cell->row);

            if(!row || ((*row) >= row_count))
            {
                return nullopt;
            }

            cell->row = *row;
            return cell;
        };

        vector<grid_cell_t> selection;
        selection.reserve(state->selection.size());
        set<pair<uint64_t, uint64_t>> selected_cell_set;

        for(const auto &cell : state->selection)
        {
            auto mapped = remap(cell);

            if(mapped && selected_cell_set.emplace(mapped->row, mapped->column).second)
            {
                selection.push_back(*mapped);
            }
        }

        auto active = remap(state->active);
        auto anchor = remap(state->anchor);

        if(!active && !selection.empty())
        {
            active = selection.back();
        }

        auto retained_owner = get_retained_owner();
        uint64_t previous_row_count = state->row_count;
        REQUIRE(row_count <= static_cast<uint64_t>(numeric_limits<int64_t>::max()), error_key_t::selected_item_index_out_of_range);
        auto previous_selection = state->selection;
        int64_t previous_selected = get_selected_index();
        cancel_edit();

        if(!state->reader)
        {
            state->row_list.resize(static_cast<size_t>(row_count));
        }

        state->row_count = row_count;
        state->model_generation++;
        state->hover.reset();
        state->pressed.reset();
        state->last_click.reset();
        state->selection = move(selection);
        state->active = active;
        state->anchor = state->multi_select ? (anchor ? anchor : active) : active;
        auto notify_selection = state->create_selection_notification(*this, previous_selection, previous_selected);
        clamp_view();
        invalidate();
        notify_property_changed(U"row_count", previous_row_count, row_count);
        notify_selection();
    }

    grid_value_t grid::read_cell_value(uint64_t row, uint64_t column) const
    {
        REQUIRE((row < state->row_count) && (column < static_cast<uint64_t>(state->column_list.size())), error_key_t::selected_item_index_out_of_range);

        if(state->reader)
        {
            return state->reader(row, column);
        }

        const auto &cell_list = state->row_list[static_cast<size_t>(row)];
        return (column < static_cast<uint64_t>(cell_list.size())) ? cell_list[static_cast<size_t>(column)] : grid_value_t{u32string{}};
    }

    bool grid::write_cell_value(uint64_t row, uint64_t column, const grid_value_t &value, u32string &error)
    {
        REQUIRE((row < state->row_count) && (column < static_cast<uint64_t>(state->column_list.size())), error_key_t::selected_item_index_out_of_range);

        if(state->writer)
        {
            return state->writer(row, column, value, error);
        }

        if(state->reader)
        {
            error = convert_str_to_u32str(engine_error(error_key_t::grid_provider_read_only).what());
            return false;
        }

        auto &cell_list = state->row_list[static_cast<size_t>(row)];
        cell_list.resize(max(cell_list.size(), static_cast<size_t>(column) + size_t{1u}), grid_value_t{u32string{}});
        cell_list[static_cast<size_t>(column)] = value;
        return true;
    }

    grid_value_t grid::get_cell_value(uint64_t row, uint64_t column) const
    {
        REQUIRE((row < state->row_count) && (column < static_cast<uint64_t>(state->column_list.size())), error_key_t::selected_item_index_out_of_range);
        return read_cell_value(row, column);
    }

    void grid::set_cell_value(uint64_t row, uint64_t column, grid_value_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE((row < state->row_count) && (column < static_cast<uint64_t>(state->column_list.size())), error_key_t::selected_item_index_out_of_range);
        u32string error;
        REQUIRE(write_cell_value(row, column, value, error), error_key_t::grid_value_rejected, convert_u32str_to_str(error));
        invalidate();
        emit_cell_event(on_cell_value_changed, {row, column});
    }

    void grid::set_data_provider(uint64_t row_count, value_provider_t reader, value_writer_t writer)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE(static_cast<bool>(reader), error_key_t::control_focus_failed);
        REQUIRE(row_count <= static_cast<uint64_t>(numeric_limits<int64_t>::max()), error_key_t::selected_item_index_out_of_range);
        uint64_t previous_row_count = state->row_count;
        auto previous_selection = state->selection;
        int64_t previous_selected = get_selected_index();
        cancel_edit();
        state->reader = move(reader);
        state->writer = move(writer);
        state->row_list.clear();
        state->row_count = row_count;
        state->model_generation++;
        state->selection.clear();
        state->active.reset();
        state->anchor.reset();
        auto notify_selection = state->create_selection_notification(*this, previous_selection, previous_selected);
        clamp_view();
        invalidate();
        notify_property_changed(U"row_count", previous_row_count, row_count);
        notify_selection();
    }

    void grid::set_cell_renderer(cell_renderer_t renderer)
    {
        auto retained_owner = get_retained_owner();
        state->renderer = move(renderer);
        invalidate();
    }

    void grid::set_edit_validator(edit_validator_t validator)
    {
        auto retained_owner = get_retained_owner();
        state->validator = move(validator);
    }

    void grid::refresh_data()
    {
        auto retained_owner = get_retained_owner();
        state->hover.reset();
        state->pressed.reset();
        state->last_click.reset();
        clamp_view();
        invalidate();
    }

    u32string grid::get_value_text(const grid_value_t &value)
    {
        return visit([](const auto &item) -> u32string
        {
            using value_type = decay_t<decltype(item)>;

            if constexpr(is_same_v<value_type, u32string>)
            {
                return item;
            }
            else if constexpr(is_same_v<value_type, bool>)
            {
                return item ? U"true" : U"false";
            }
            else
            {
                char buffer[128]{};
                auto result = to_chars(begin(buffer), end(buffer), item);
                REQUIRE(result.ec == errc{}, error_key_t::control_focus_failed);
                return convert_str_to_u32str(string(buffer, result.ptr));
            }
        },
        value);
    }

    optional<grid_cell_t> grid::get_cell_at(double local_left, double local_top) const
    {
        auto layout = get_layout();

        if((!isfinite(local_left) || !isfinite(local_top)) || (((local_left < 0.0) || (local_left >= layout.body_width)) || ((local_top < layout.header) || (local_top >= (layout.header + layout.body_height)))))
        {
            return {};
        }

        double row_position = (local_top - layout.header) / static_cast<double>(state->row_height);

        if(row_position >= static_cast<double>(state->row_count - min(state->row_count, state->scroll_offset)))
        {
            return {};
        }

        uint64_t row = state->scroll_offset + static_cast<uint64_t>(row_position);

        if((row >= state->row_count) || state->column_list.empty())
        {
            return {};
        }

        auto found = upper_bound(state->column_offset.begin(), state->column_offset.end(), local_left, [this](double point, uint64_t offset)
        {
            return point < get_relative_coordinate(offset, state->horizontal_offset);
        });

        uint64_t column = (found == state->column_offset.begin()) ? 0u : static_cast<uint64_t>((found - state->column_offset.begin()) - 1);

        if(column >= static_cast<uint64_t>(state->column_list.size()))
        {
            if(state->selection_mode != grid_selection_mode_t::row)
            {
                return {};
            }

            column = static_cast<uint64_t>(state->column_list.size()) - 1u;
        }

        return grid_cell_t{row, column};
    }

    bool grid::is_blank_at(double local_left, double local_top) const
    {
        auto layout = get_layout();

        if((!isfinite(local_left) || !isfinite(local_top)) || (((local_left < 0.0) || (local_left >= layout.body_width)) || ((local_top < layout.header) || (local_top >= (layout.header + layout.body_height)))))
        {
            return false;
        }

        return !get_cell_at(local_left, local_top).has_value();
    }

    render_rectangle_t grid::get_cell_rectangle(uint64_t row, uint64_t column) const
    {
        REQUIRE((row < state->row_count) && (column < static_cast<uint64_t>(state->column_list.size())), error_key_t::selected_item_index_out_of_range);
        auto layout = get_layout();
        return {get_relative_coordinate(state->column_offset[static_cast<size_t>(column)], state->horizontal_offset), layout.header + ((get_relative_coordinate(row, state->scroll_offset)) * static_cast<double>(state->row_height)), static_cast<double>(state->column_list[static_cast<size_t>(column)].width), static_cast<double>(state->row_height)};
    }

    rectangle_t grid::get_input_rectangle() const
    {
        if(!state->edit_cell)
        {
            return rectangle_t{0u, 0u, 0u, 0u};
        }

        auto rectangle = get_cell_rectangle(state->edit_cell->row, state->edit_cell->column);
        auto layout = get_layout();
        uint64_t left = convert_to_coordinate(ceil(max(0.0, rectangle.left)));
        uint64_t top = convert_to_coordinate(ceil(max(layout.header, rectangle.top)));
        uint64_t right = convert_to_coordinate(floor(min(layout.body_width, rectangle.left + rectangle.width)));
        uint64_t bottom = convert_to_coordinate(floor(min(layout.header + layout.body_height, rectangle.top + rectangle.height)));
        return rectangle_t{left, top, right - min(right, left), bottom - min(bottom, top)};
    }

    int64_t grid::get_header_column_at(double left, double top) const
    {
        auto layout = get_layout();

        if((!isfinite(left) || !isfinite(top)) || (((left < 0.0) || (left >= layout.body_width)) || ((top < 0.0) || (top >= layout.header))))
        {
            return -1;
        }

        auto found = upper_bound(state->column_offset.begin(), state->column_offset.end(), left, [this](double x, uint64_t offset)
        {
            return x < get_relative_coordinate(offset, state->horizontal_offset);
        });

        size_t index = (found == state->column_offset.begin()) ? 0u : static_cast<size_t>((found - state->column_offset.begin()) - 1);
        return (index < state->column_list.size()) ? static_cast<int64_t>(index) : -1;
    }

    int64_t grid::get_column_boundary_at(double left, double top) const
    {
        auto layout = get_layout();

        if((!isfinite(left) || !isfinite(top)) || (((left < 0.0) || (left >= layout.body_width)) || ((top < 0.0) || (top >= layout.header))))
        {
            return -1;
        }

        auto found = lower_bound(state->column_offset.begin() + 1, state->column_offset.end(), left - implementation::COLUMN_RESIZE_MARGIN, [this](uint64_t offset, double x)
        {
            return get_relative_coordinate(offset, state->horizontal_offset) < x;
        });

        if((found != state->column_offset.end()) && (abs(get_relative_coordinate(*found, state->horizontal_offset) - left) <= implementation::COLUMN_RESIZE_MARGIN))
        {
            return static_cast<int64_t>((found - state->column_offset.begin()) - 1);
        }

        return -1;
    }

    grid_selection_mode_t grid::get_selection_mode() const
    {
        return state->selection_mode;
    }

    void grid::set_selection_mode(grid_selection_mode_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE((value == grid_selection_mode_t::cell) || (value == grid_selection_mode_t::row), error_key_t::property_type_mismatch, "selection_mode");

        if(state->selection_mode == value)
        {
            return;
        }

        auto previous_value = state->selection_mode;
        state->selection_mode = value;
        clear_selection();
        invalidate();
        notify_property_changed(U"selection_mode", previous_value, value);
    }

    bool grid::get_multi_select() const
    {
        return state->multi_select;
    }

    void grid::set_multi_select(bool value)
    {
        auto retained_owner = get_retained_owner();
        auto previous_value = state->multi_select;
        auto previous_selection = state->selection;
        int64_t previous_selected = get_selected_index();
        state->multi_select = value;

        if(!value && !state->selection.empty())
        {
            if(!state->active || !get_cell_selected(state->active->row, state->active->column))
            {
                state->active = state->selection.back();
            }

            state->selection = {*state->active};
            state->anchor = state->active;
        }

        notify_selection_changed(previous_selection, previous_selected);
        notify_property_changed(U"multi_select", previous_value, value);
    }

    const vector<grid_cell_t> &grid::get_selected_cell_list() const
    {
        return state->selection;
    }

    bool grid::get_cell_selected(uint64_t row, uint64_t column) const
    {
        return any_of(state->selection.begin(), state->selection.end(), [this, row, column](const grid_cell_t &cell)
        {
            return (cell.row == row) && ((state->selection_mode == grid_selection_mode_t::row) || (cell.column == column));
        });
    }

    void grid::select_cell(uint64_t row, uint64_t column, bool extend, bool toggle)
    {
        REQUIRE((row < state->row_count) && ((column < static_cast<uint64_t>(state->column_list.size())) || ((state->selection_mode == grid_selection_mode_t::row) && (column == 0u))), error_key_t::selected_item_index_out_of_range);
        auto retained_owner = get_retained_owner();
        auto previous_selection = state->selection;
        int64_t previous_selected = get_selected_index();
        grid_cell_t cell{row, (state->selection_mode == grid_selection_mode_t::row) ? 0u : column};

        if((extend && state->multi_select) && state->anchor)
        {
            if(!toggle)
            {
                state->selection.clear();
            }

            uint64_t first_column = (state->selection_mode == grid_selection_mode_t::row) ? 0u : min(state->anchor->column, cell.column);
            uint64_t last_column = (state->selection_mode == grid_selection_mode_t::row) ? 0u : max(state->anchor->column, cell.column);

            for(uint64_t item_row = min(state->anchor->row, cell.row);item_row <= max(state->anchor->row, cell.row);item_row++)
            {
                for(uint64_t item_column = first_column;item_column <= last_column;item_column++)
                {
                    if(!toggle || !get_cell_selected(item_row, item_column))
                    {
                        state->selection.push_back({item_row, item_column});
                    }
                }
            }
        }
        else if(toggle && state->multi_select)
        {
            auto found = find_if(state->selection.begin(), state->selection.end(), [cell](const grid_cell_t &value)
            {
                return value == cell;
            });

            if(found == state->selection.end())
            {
                state->selection.push_back(cell);
            }
            else
            {
                state->selection.erase(found);
            }

            state->anchor = cell;
        }
        else
        {
            state->selection = {cell};
            state->anchor = cell;
        }

        state->active = state->selection.empty() ? optional<grid_cell_t>{} : optional<grid_cell_t>{cell};
        notify_selection_changed(previous_selection, previous_selected);
    }

    void grid::clear_selection()
    {
        auto retained_owner = get_retained_owner();
        auto previous_selection = state->selection;
        int64_t previous_selected = get_selected_index();
        state->selection.clear();
        state->active.reset();
        state->anchor.reset();
        notify_selection_changed(previous_selection, previous_selected);
    }

    int64_t grid::get_selected_index() const
    {
        return state->active ? static_cast<int64_t>(state->active->row) : -1;
    }

    void grid::set_selected_index(int64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE((value >= -1) && ((value < 0) || (static_cast<uint64_t>(value) < state->row_count)), error_key_t::selected_item_index_out_of_range);

        if(value < 0)
        {
            clear_selection();
        }
        else
        {
            select_cell(static_cast<uint64_t>(value), state->active ? state->active->column : 0u);
            reveal_row(static_cast<uint64_t>(value));
        }
    }

    uint64_t grid::get_scroll_offset() const
    {
        return state->scroll_offset;
    }

    void grid::set_scroll_offset(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous_value = state->scroll_offset;
        state->scroll_offset = min(value, get_layout().maximum_row_offset);
        state->hover.reset();

        if(previous_value != state->scroll_offset)
        {
            notify_viewport_changed();
        }
    }

    uint64_t grid::get_horizontal_scroll_offset() const
    {
        return state->horizontal_offset;
    }

    void grid::set_horizontal_scroll_offset(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous_value = state->horizontal_offset;
        state->horizontal_offset = min(value, get_layout().maximum_column_offset);
        state->hover.reset();

        if(previous_value != state->horizontal_offset)
        {
            notify_viewport_changed();
        }
    }

    uint64_t grid::get_row_height() const
    {
        return state->row_height;
    }

    void grid::set_row_height(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE(value > 0u, error_key_t::positive_row_height_required);
        auto previous_value = state->row_height;

        if(state->row_height == value)
        {
            return;
        }

        state->row_height = value;
        clamp_view();
        end_scrollbar_drag();
        refresh_editor_viewport();
        notify_property_changed(U"row_height", previous_value, value, &on_row_height_changed);
    }

    uint64_t grid::get_header_height() const
    {
        return state->header_height;
    }

    void grid::set_header_height(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous_value = state->header_height;

        if(state->header_height == value)
        {
            return;
        }

        state->header_height = value;
        clamp_view();
        end_scrollbar_drag();
        refresh_editor_viewport();
        notify_property_changed(U"header_height", previous_value, value, &on_header_height_changed);
    }

    uint64_t grid::get_visible_row_count() const
    {
        return get_layout().visible_row_count;
    }

    uint64_t grid::get_maximum_scroll_offset() const
    {
        return get_layout().maximum_row_offset;
    }

    uint64_t grid::get_maximum_horizontal_scroll_offset() const
    {
        return get_layout().maximum_column_offset;
    }

    bool grid::get_vertical_scrollbar_visible() const
    {
        return get_layout().vertical;
    }

    bool grid::get_horizontal_scrollbar_visible() const
    {
        return get_layout().horizontal;
    }

    void grid::set_column_width(uint64_t column, uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE((column < static_cast<uint64_t>(state->column_list.size())) && (value > 0u), error_key_t::positive_rect_required);
        uint64_t previous = state->column_list[static_cast<size_t>(column)].width;

        if(previous == value)
        {
            return;
        }

        REQUIRE(value <= (static_cast<uint64_t>(numeric_limits<int64_t>::max()) - (state->column_offset.back() - previous)), error_key_t::positive_rect_required);
        state->column_list[static_cast<size_t>(column)].width = value;
        rebuild_column_offset();
        clamp_view();

        if(state->drag_mode != implementation::drag_mode_t::column)
        {
            end_scrollbar_drag();
        }

        refresh_editor_viewport();
        invalidate();
        grid_column_event_args_t event{{}, static_cast<size_t>(column), value};
        on_column_width_changed.call(*this, event);
        event_args_t changed;
        on_column_list_changed.call(*this, changed);
    }

    grid::scrollbar_geometry_t grid::get_scrollbar_geometry(bool vertical) const
    {
        auto layout = get_layout();
        scrollbar_geometry_t result;
        result.maximum = vertical ? layout.maximum_row_offset : layout.maximum_column_offset;
        result.track = vertical ? render_rectangle_t{layout.body_width, layout.header, min(layout.width, implementation::SCROLLBAR_WIDTH), layout.body_height} : render_rectangle_t{0.0, layout.header + layout.body_height, layout.body_width, min(max(0.0, layout.height - layout.header), implementation::SCROLLBAR_WIDTH)};
        double length = vertical ? result.track.height : result.track.width;

        if((result.maximum == 0u) || (length <= 0.0))
        {
            return result;
        }

        double total = vertical ? (static_cast<double>(state->row_count) * static_cast<double>(state->row_height)) : static_cast<double>(state->column_offset.back());
        double thumb = clamp((length * length) / max(length, total), min(length * 0.5, implementation::MINIMUM_THUMB_SIZE), length);
        result.travel = length - thumb;
        uint64_t offset = vertical ? state->scroll_offset : state->horizontal_offset;
        double shift = result.travel * (static_cast<double>(offset) / static_cast<double>(result.maximum));
        result.thumb = vertical ? render_rectangle_t{result.track.left, result.track.top + shift, result.track.width, thumb} : render_rectangle_t{result.track.left + shift, result.track.top, thumb, result.track.height};
        return result;
    }

    bool grid::begin_scrollbar_drag(double left, double top)
    {
        end_scrollbar_drag();

        if((!get_enabled() || !get_visible()) || (!isfinite(left) || !isfinite(top)))
        {
            return false;
        }

        int64_t boundary = get_column_boundary_at(left, top);

        if(boundary >= 0)
        {
            state->drag_mode = implementation::drag_mode_t::column;
            state->drag_column = static_cast<uint64_t>(boundary);
            state->drag_column_width = state->column_list[static_cast<size_t>(boundary)].width;
            state->drag_start = left;
            state->header_pressed = -1;
            return true;
        }

        for(bool vertical : {true, false})
        {
            auto geometry = get_scrollbar_geometry(vertical);

            if((geometry.maximum == 0u) || (((left < geometry.track.left) || (left >= (geometry.track.left + geometry.track.width))) || ((top < geometry.track.top) || (top >= (geometry.track.top + geometry.track.height)))))
            {
                continue;
            }

            double point = vertical ? top : left;
            double thumb = vertical ? geometry.thumb.top : geometry.thumb.left;
            double size = vertical ? geometry.thumb.height : geometry.thumb.width;
            uint64_t offset = vertical ? state->scroll_offset : state->horizontal_offset;
            uint64_t page = vertical ? get_visible_row_count() : static_cast<uint64_t>(max(1.0, get_layout().body_width));

            if(point < thumb)
            {
                offset -= min(offset, page);
            }
            else if(point >= (thumb + size))
            {
                offset += min(geometry.maximum - offset, page);
            }

            if(vertical)
            {
                set_scroll_offset(offset);
            }
            else
            {
                set_horizontal_scroll_offset(offset);
            }

            geometry = get_scrollbar_geometry(vertical);
            state->drag_mode = vertical ? implementation::drag_mode_t::vertical : implementation::drag_mode_t::horizontal;
            state->drag_start = point;
            state->drag_thumb_start = vertical ? geometry.thumb.top : geometry.thumb.left;
            state->pressed.reset();
            invalidate();
            return true;
        }

        return false;
    }

    void grid::update_scrollbar_drag(double left, double top)
    {
        if(!isfinite(left) || !isfinite(top))
        {
            return;
        }

        if(state->drag_mode == implementation::drag_mode_t::column)
        {
            double width = clamp(static_cast<double>(state->drag_column_width) + (left - state->drag_start), static_cast<double>(implementation::MINIMUM_COLUMN_WIDTH), static_cast<double>(numeric_limits<int64_t>::max()));
            set_column_width(state->drag_column, static_cast<uint64_t>(width));
            return;
        }

        if(state->drag_mode == implementation::drag_mode_t::none)
        {
            return;
        }

        bool vertical = state->drag_mode == implementation::drag_mode_t::vertical;
        auto geometry = get_scrollbar_geometry(vertical);

        if(geometry.travel <= numeric_limits<double>::epsilon())
        {
            return;
        }

        double origin = vertical ? geometry.track.top : geometry.track.left;
        double point = state->drag_thumb_start + ((vertical ? top : left) - state->drag_start);
        double ratio = (clamp(point, origin, origin + geometry.travel) - origin) / geometry.travel;
        uint64_t offset = (ratio >= 1.0) ? geometry.maximum : static_cast<uint64_t>(round(ratio * static_cast<double>(geometry.maximum)));

        if(vertical)
        {
            set_scroll_offset(offset);
        }
        else
        {
            set_horizontal_scroll_offset(offset);
        }
    }

    void grid::end_scrollbar_drag()
    {
        if(state->drag_mode != implementation::drag_mode_t::none)
        {
            state->drag_mode = implementation::drag_mode_t::none;
            invalidate();
        }
    }

    bool grid::get_read_only() const
    {
        return state->read_only;
    }

    void grid::set_read_only(bool value)
    {
        auto retained_owner = get_retained_owner();
        auto previous_value = state->read_only;
        state->read_only = value;

        if(value)
        {
            cancel_edit();
        }

        notify_property_changed(U"read_only", previous_value, value);
    }

    bool grid::get_editing() const
    {
        return state->edit_cell.has_value();
    }

    optional<grid_cell_t> grid::get_edit_cell() const
    {
        return state->edit_cell;
    }

    const u32string &grid::get_edit_text() const
    {
        return state->edit_text;
    }

    void grid::set_edit_text(const u32string &value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = state->edit_text;
        auto next = state->editor.normalize_text(value);
        state->edit_text = next;
        state->edit_error.clear();
        state->editor.clamp_selection();
        notify_property_changed(U"edit_text", previous, next);
    }

    const u32string &grid::get_edit_error() const
    {
        return state->edit_error;
    }

    void grid::emit_cell_event(event_container<grid_cell_event_args_t> &handler, grid_cell_t cell, const u32string &error)
    {
        auto retained_owner = get_retained_owner();
        grid_cell_event_args_t event{{}, cell.row, cell.column, error};
        handler.call(*this, event);
    }

    void grid::refresh_editor_viewport() const
    {
        if(state->edit_cell)
        {
            auto rectangle = get_cell_rectangle(state->edit_cell->row, state->edit_cell->column);
            state->editor.set_viewport_override(render_context::get_inset_rectangle(rectangle, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING));
        }
    }

    void grid::refresh_editor_focus(bool acquire)
    {
        if(state->pending_cell)
        {
            return;
        }

        auto &runtime = get_runtime();

        if(((acquire || (runtime.focus == get_id())) && runtime.get_owning_window(*this)) && runtime.is_interactable(*this))
        {
            focus();
        }
    }

    void grid::set_user_edit_text(const u32string &value)
    {
        auto retained_owner = get_retained_owner();
        bool integer = holds_alternative<int64_t>(state->old_value);
        bool floating = holds_alternative<double>(state->old_value);

        if(integer || floating)
        {
            size_t index = 0u;

            if((index < value.size()) && (value[index] == U'-'))
            {
                index++;
            }

            bool digits = false;

            while((index < value.size()) && ((value[index] >= U'0') && (value[index] <= U'9')))
            {
                digits = true;
                index++;
            }

            if((floating && (index < value.size())) && (value[index] == U'.'))
            {
                index++;

                while((index < value.size()) && ((value[index] >= U'0') && (value[index] <= U'9')))
                {
                    digits = true;
                    index++;
                }
            }

            if(((floating && digits) && (index < value.size())) && ((value[index] == U'e') || (value[index] == U'E')))
            {
                index++;

                if((index < value.size()) && ((value[index] == U'-') || (value[index] == U'+')))
                {
                    index++;
                }

                while((index < value.size()) && ((value[index] >= U'0') && (value[index] <= U'9')))
                {
                    index++;
                }
            }

            if(index != value.size())
            {
                return;
            }
        }

        set_edit_text(value);
    }

    bool grid::begin_edit(uint64_t row, uint64_t column)
    {
        auto retained_owner = get_retained_owner();
        close_choice_popup();

        if(!state->can_edit_cell(*this, row, column))
        {
            return false;
        }

        grid_cell_t cell{row, column};

        if(state->edit_cell)
        {
            if((*state->edit_cell) == cell)
            {
                return true;
            }

            if(!commit_edit())
            {
                return false;
            }
        }

        if(state->edit_cell || !state->can_edit_cell(*this, row, column))
        {
            return false;
        }

        uint64_t model_generation = state->model_generation;
        uint64_t edit_generation = state->edit_generation;
        auto value = get_cell_value(row, column);

        if((state->model_generation != model_generation) || (state->edit_generation != edit_generation))
        {
            return false;
        }

        select_cell(row, column);

        if(((state->model_generation != model_generation) || (state->edit_generation != edit_generation)) || !state->can_edit_cell(*this, row, column))
        {
            return false;
        }

        state->edit_generation++;
        edit_generation = state->edit_generation;
        state->edit_cell = cell;
        state->old_value = value;
        state->edit_error.clear();
        refresh_editor_viewport();
        set_edit_text(get_value_text(value));

        if(state->edit_generation != edit_generation)
        {
            return false;
        }

        state->editor.select(0u, static_cast<uint64_t>(state->edit_text.size()));
        invalidate();
        refresh_editor_focus(true);

        if(state->edit_generation != edit_generation)
        {
            return false;
        }

        emit_cell_event(on_edit_started, cell);
        return true;
    }

    bool grid::get_cell_value_choice_list(uint64_t row, uint64_t column, vector<grid_value_t> &choice_list) const
    {
        choice_list.clear();

        if((row < state->row_count) && (column < static_cast<uint64_t>(state->column_list.size())))
        {
            if(holds_alternative<bool>(read_cell_value(row, column)))
            {
                choice_list = {false, true};
                return true;
            }
        }

        return false;
    }

    bool grid::begin_choice(uint64_t row, uint64_t column)
    {
        auto retained_owner = get_retained_owner();

        if(!state->can_edit_cell(*this, row, column))
        {
            return false;
        }

        uint64_t model_generation = state->model_generation;
        uint64_t edit_generation = state->edit_generation;
        vector<grid_value_t> choice_list;

        if(!get_cell_value_choice_list(row, column, choice_list) || choice_list.empty())
        {
            return false;
        }

        if((state->model_generation != model_generation) || (state->edit_generation != edit_generation))
        {
            return false;
        }

        select_cell(row, column);

        if(((state->model_generation != model_generation) || (state->edit_generation != edit_generation)) || !state->can_edit_cell(*this, row, column))
        {
            return false;
        }

        state->edit_generation++;
        state->choice_cell = grid_cell_t{row, column};
        state->choice_list = move(choice_list);
        state->choice_offset = 0u;
        state->choice_hover = -1;
        invalidate();
        return true;
    }

    void grid::close_choice_popup()
    {
        if(state->choice_cell)
        {
            state->edit_generation++;
            state->choice_cell.reset();
            state->choice_list.clear();
            state->choice_hover = -1;
            invalidate();
        }
    }

    render_rectangle_t grid::get_choice_popup_rectangle() const
    {
        if((!state->choice_cell || state->choice_list.empty()) || !state->can_edit_cell(*this, state->choice_cell->row, state->choice_cell->column))
        {
            return {};
        }

        auto cell_rectangle = get_cell_rectangle(state->choice_cell->row, state->choice_cell->column);
        auto layout = get_layout();
        double row_height = static_cast<double>(state->row_height);
        double height = min(row_height * static_cast<double>(state->choice_list.size()), layout.body_height);
        double width = max(min(cell_rectangle.width, layout.body_width), min(implementation::CHOICE_MINIMUM_WIDTH, layout.body_width));
        double left = clamp(cell_rectangle.left, 0.0, max(0.0, layout.body_width - width));
        double top = cell_rectangle.top + cell_rectangle.height;

        if((top + height) > (layout.header + layout.body_height))
        {
            top = max(layout.header, cell_rectangle.top - height);
        }

        return {left, top, width, min(height, max(0.0, (layout.header + layout.body_height) - top))};
    }

    size_t grid::get_visible_choice_count() const
    {
        double rows = floor(get_choice_popup_rectangle().height / static_cast<double>(state->row_height));
        return min(state->choice_list.size(), max(size_t{1u}, static_cast<size_t>(rows)));
    }

    size_t grid::get_choice_offset() const
    {
        return min(state->choice_offset, state->choice_list.size() - get_visible_choice_count());
    }

    int64_t grid::get_choice_index_at(double left, double top) const
    {
        auto popup = get_choice_popup_rectangle();

        if((popup.width <= 0.0) || ((left < popup.left) || (left >= (popup.left + popup.width))))
        {
            return -1;
        }

        if((top < popup.top) || (top >= (popup.top + popup.height)))
        {
            return -1;
        }

        size_t row = static_cast<size_t>((top - popup.top) / static_cast<double>(state->row_height));
        return (row < get_visible_choice_count()) ? static_cast<int64_t>(get_choice_offset() + row) : -1;
    }

    bool grid::commit_choice(int64_t index)
    {
        if((!state->choice_cell || (index < 0)) || (static_cast<size_t>(index) >= state->choice_list.size()))
        {
            return false;
        }

        auto cell = *state->choice_cell;

        if(!state->can_edit_cell(*this, cell.row, cell.column))
        {
            close_choice_popup();
            return false;
        }

        auto value = state->choice_list[static_cast<size_t>(index)];
        uint64_t model_generation = state->model_generation;
        uint64_t edit_generation = state->edit_generation;
        auto old_value = get_cell_value(cell.row, cell.column);

        if(((state->model_generation != model_generation) || (state->edit_generation != edit_generation)) || !state->can_edit_cell(*this, cell.row, cell.column))
        {
            return false;
        }

        close_choice_popup();
        state->edit_generation++;
        state->edit_cell = cell;
        state->old_value = move(old_value);
        state->edit_text = get_value_text(state->old_value);
        state->editor.invalidate_text_layout();
        state->edit_error.clear();
        return commit_edit(value);
    }

    bool grid::fail_edit(const u32string &message)
    {
        state->edit_error = message;
        invalidate();

        if(state->edit_cell)
        {
            emit_cell_event(on_edit_failed, *state->edit_cell, state->edit_error);
        }

        return false;
    }

    bool grid::fail_edit(error_key_t key)
    {
        return fail_edit(convert_str_to_u32str(engine_error(key).what()));
    }

    bool grid::commit_edit()
    {
        auto retained_owner = get_retained_owner();

        if(!state->edit_cell)
        {
            return false;
        }

        grid_value_t value = state->old_value;

        if(holds_alternative<u32string>(value))
        {
            value = state->edit_text;
        }
        else
        {
            string text = convert_u32str_to_str(state->edit_text);
            size_t first = text.find_first_not_of(" \t\r\n");
            size_t last = text.find_last_not_of(" \t\r\n");

            if(first == string::npos)
            {
                return fail_edit(error_key_t::grid_value_required);
            }

            text = text.substr(first, (last - first) + size_t{1u});

            if(holds_alternative<bool>(value))
            {
                if((text == "true") || (text == "1"))
                {
                    value = true;
                }
                else if((text == "false") || (text == "0"))
                {
                    value = false;
                }
                else
                {
                    return fail_edit(error_key_t::grid_boolean_required);
                }
            }
            else
            {
                if(text.front() == '+')
                {
                    text.erase(text.begin());
                }

                if(holds_alternative<int64_t>(value))
                {
                    int64_t number = 0;
                    auto result = from_chars(text.data(), text.data() + text.size(), number);

                    if((result.ec != errc{}) || (result.ptr != (text.data() + text.size())))
                    {
                        return fail_edit(error_key_t::grid_integer_required);
                    }

                    value = number;
                }
                else
                {
                    double number = 0.0;
                    auto result = from_chars(text.data(), text.data() + text.size(), number);

                    if(((result.ec != errc{}) || (result.ptr != (text.data() + text.size()))) || !isfinite(number))
                    {
                        return fail_edit(error_key_t::grid_finite_number_required);
                    }

                    value = number;
                }
            }
        }

        return commit_edit(value);
    }

    bool grid::commit_edit(const grid_value_t &value)
    {
        auto retained_owner = get_retained_owner();

        if(!state->edit_cell)
        {
            return false;
        }

        if(value.index() != state->old_value.index())
        {
            return fail_edit(error_key_t::grid_cell_type_mismatch);
        }

        if(holds_alternative<double>(value) && !isfinite(get<double>(value)))
        {
            return fail_edit(error_key_t::grid_finite_number_required);
        }

        auto cell = *state->edit_cell;
        uint64_t edit_generation = state->edit_generation;
        uint64_t model_generation = state->model_generation;

        auto is_current_edit = [&]()
        {
            return ((state->edit_generation == edit_generation) && (state->model_generation == model_generation)) && state->can_edit_cell(*this, cell.row, cell.column);
        };

        u32string error;
        bool accepted = false;

        try
        {
            bool valid = !state->validator || state->validator(cell, value, error);

            if(!is_current_edit())
            {
                return false;
            }

            if(!valid)
            {
                return error.empty() ? fail_edit(error_key_t::grid_value_rejected) : fail_edit(error);
            }

            accepted = write_cell_value(cell.row, cell.column, value, error);
        }
        catch(const exception &failure)
        {
            return is_current_edit() && fail_edit(convert_str_to_u32str(get_error_message(failure)));
        }

        if(!is_current_edit())
        {
            return false;
        }

        if(!accepted)
        {
            return error.empty() ? fail_edit(error_key_t::grid_value_rejected) : fail_edit(error);
        }

        state->edit_generation++;
        state->edit_cell.reset();
        state->editor.set_viewport_override(nullopt);
        state->edit_error.clear();
        invalidate();
        refresh_editor_focus(false);
        emit_cell_event(on_cell_value_changed, cell);
        emit_cell_event(on_edit_committed, cell);
        return true;
    }

    void grid::cancel_edit()
    {
        auto retained_owner = get_retained_owner();
        state->pending_cell.reset();
        close_choice_popup();
        state->cancel_current_edit(*this);
    }

    text_editor *grid::get_editor()
    {
        refresh_editor_viewport();
        return state->edit_cell ? &state->editor : nullptr;
    }

    const text_editor *grid::get_editor() const
    {
        refresh_editor_viewport();
        return state->edit_cell ? &state->editor : nullptr;
    }

    void grid::update_hover(double left, double top)
    {
        auto cell = get_cell_at(left, top);
        int64_t header = get_header_column_at(left, top);

        if((cell != state->hover) || (header != state->header_hover))
        {
            state->hover = cell;
            state->header_hover = header;
            invalidate();
        }
    }

    void grid::finish_cell_activation()
    {
        if(!state->pending_cell)
        {
            return;
        }

        auto cell = *state->pending_cell;
        bool extend = state->pending_extend;
        bool toggle = state->pending_toggle;

        if(((cell.row >= state->row_count) || (cell.column >= static_cast<uint64_t>(state->column_list.size()))) || (!get_enabled() || !get_visible()))
        {
            state->pending_cell.reset();
            return;
        }

        try
        {
            if((state->edit_cell && (((*state->edit_cell) != cell) || (state->multi_select && (extend || toggle)))) && !commit_edit())
            {
                state->cancel_current_edit(*this);

                if(!state->pending_cell || get_runtime().is_disposed(*this))
                {
                    return;
                }
            }

            select_cell(cell.row, cell.column, extend, toggle);

            if(!state->pending_cell || get_runtime().is_disposed(*this))
            {
                return;
            }

            auto now = chrono::steady_clock::now();
            bool same = (state->last_click && (state->last_click->row == cell.row)) && ((state->selection_mode == grid_selection_mode_t::row) || (state->last_click->column == cell.column));

            if((same && !extend) && (!toggle && ((now - state->last_click_time) <= implementation::DOUBLE_CLICK_INTERVAL)))
            {
                state->last_click.reset();
                emit_cell_event(on_cell_double_click, cell);
            }
            else
            {
                state->last_click = cell;
                state->last_click_time = now;
            }

            if((!state->multi_select || (!extend && !toggle)) && (state->pending_cell && !get_runtime().is_disposed(*this)))
            {
                if(!begin_choice(cell.row, cell.column))
                {
                    begin_edit(cell.row, cell.column);
                }
            }
        }
        catch(...)
        {
            state->pending_cell.reset();
            throw;
        }

        state->pending_cell.reset();

        if(!get_runtime().is_disposed(*this))
        {
            refresh_editor_focus(true);
        }
    }

    void grid::activate_cell(grid_cell_t cell, bool extend, bool toggle)
    {
        bool pending = state->pending_cell.has_value();
        state->pending_cell = cell;
        state->pending_extend = extend;
        state->pending_toggle = toggle;

        if(pending)
        {
            return;
        }

        auto &runtime = get_runtime();

        if(((state->edit_cell && (((*state->edit_cell) != cell) || (state->multi_select && (extend || toggle)))) && (runtime.focus == get_id())) && runtime.get_connection().get_connected())
        {
            runtime.hide_input_ui([&runtime, id = get_id()](const json &response)
            {
                auto item = dynamic_pointer_cast<grid>(runtime.get_widget(id));

                if(!item)
                {
                    return;
                }

                if((response.value(get_response_key(response_key_t::ok), false) && (runtime.focus == id)) && runtime.is_interactable(*item))
                {
                    item->finish_cell_activation();
                }
                else
                {
                    item->state->pending_cell.reset();
                }
            });

            return;
        }

        finish_cell_activation();
    }

    void grid::process_input(control_input_event_args_t &event)
    {
        auto retained_owner = get_retained_owner();
        selection_control::process_input(event);

        if((event.type == control_input_type_t::pointer_down) || (event.type == control_input_type_t::click))
        {
            if(true)
            {
                state->ctrl = event.ctrl;
            }

            if(true)
            {
                state->shift = event.shift;
            }
        }

        if(event.type == control_input_type_t::pointer_leave)
        {
            state->hover.reset();
            state->header_hover = -1;
            invalidate();
        }
        else if((event.type == control_input_type_t::pointer_move) || (event.type == control_input_type_t::pointer_down))
        {
            auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
            double x = event.left - rectangle.left;
            double y = event.top - rectangle.top;
            update_hover(x, y);

            if(state->choice_cell)
            {
                int64_t index = get_choice_index_at(x, y);

                if(index != state->choice_hover)
                {
                    state->choice_hover = index;
                    invalidate();
                }

                if(event.type == control_input_type_t::pointer_down)
                {
                    if(index >= 0)
                    {
                        state->pressed.reset();
                        state->header_pressed = -1;
                        commit_choice(index);
                        return;
                    }

                    close_choice_popup();
                }
            }

            if(event.type == control_input_type_t::pointer_down)
            {
                state->pressed = state->hover;
                state->header_pressed = state->header_hover;
            }
        }
        else if(event.type == control_input_type_t::click)
        {
            auto cell = state->pressed;
            int64_t header = state->header_pressed;
            state->pressed.reset();
            state->header_pressed = -1;

            if((header >= 0) && (header == state->header_hover))
            {
                grid_column_event_args_t clicked{{}, static_cast<size_t>(header), state->column_list[static_cast<size_t>(header)].width};
                on_column_click.call(*this, clicked);
            }
            else if(cell && (cell == state->hover))
            {
                activate_cell(*cell, state->shift, state->ctrl);
            }
        }
        else if((event.type == control_input_type_t::scroll) && get_enabled())
        {
            if(state->choice_cell)
            {
                size_t offset = get_choice_offset();
                size_t maximum = state->choice_list.size() - get_visible_choice_count();
                int64_t step = event.steps;
                uint64_t magnitude = (step < 0) ? (static_cast<uint64_t>(-(step + int64_t{1})) + uint64_t{1u}) : static_cast<uint64_t>(step);
                size_t distance = static_cast<size_t>(min(magnitude, static_cast<uint64_t>(maximum)));
                state->choice_offset = (step < 0) ? (offset - min(offset, distance)) : (offset + min(maximum - offset, distance));
                state->choice_hover = -1;
                invalidate();
                return;
            }

            int64_t step = event.steps;
            bool horizontal = event.horizontal;
            uint64_t offset = horizontal ? state->horizontal_offset : state->scroll_offset;
            uint64_t maximum = horizontal ? get_maximum_horizontal_scroll_offset() : get_maximum_scroll_offset();
            uint64_t distance = (step < 0) ? (static_cast<uint64_t>(-(step + int64_t{1})) + 1u) : static_cast<uint64_t>(step);
            offset = (step < 0) ? (offset - min(offset, distance)) : (offset + min(maximum - min(maximum, offset), distance));

            if(horizontal)
            {
                set_horizontal_scroll_offset(offset);
            }
            else
            {
                set_scroll_offset(offset);
            }
        }
        else if((event.type == control_input_type_t::key_down) && get_enabled())
        {
            const auto &key = event.key;
            auto key_type = parse_keyboard_key(key);
            state->ctrl = event.ctrl;
            state->shift = event.shift;

            if((key_type == keyboard_key_t::control) || ((key_type == keyboard_key_t::left_control) || (key_type == keyboard_key_t::right_control)))
            {
                state->ctrl = true;
            }
            else if((key_type == keyboard_key_t::shift) || ((key_type == keyboard_key_t::left_shift) || (key_type == keyboard_key_t::right_shift)))
            {
                state->shift = true;
            }

            if(state->edit_cell)
            {
                if(key_type == keyboard_key_t::escape)
                {
                    cancel_edit();
                }
                else if(key_type == keyboard_key_t::enter)
                {
                    commit_edit();
                }

                return;
            }

            if(state->choice_cell)
            {
                if(key_type == keyboard_key_t::escape)
                {
                    close_choice_popup();
                }
                else if(key_type == keyboard_key_t::enter)
                {
                    if(state->choice_hover >= 0)
                    {
                        commit_choice(state->choice_hover);
                    }
                    else
                    {
                        close_choice_popup();
                    }
                }
                else if((key_type == keyboard_key_t::down) || (key_type == keyboard_key_t::up))
                {
                    int64_t count = static_cast<int64_t>(state->choice_list.size());

                    if(count > 0)
                    {
                        if(state->choice_hover < 0)
                        {
                            state->choice_hover = (key_type == keyboard_key_t::down) ? int64_t{0} : (count - int64_t{1});
                        }
                        else
                        {
                            state->choice_hover = clamp(state->choice_hover + ((key_type == keyboard_key_t::down) ? int64_t{1} : int64_t{-1}), int64_t{0}, count - int64_t{1});
                        }

                        size_t selected = static_cast<size_t>(state->choice_hover);
                        size_t first = get_choice_offset();
                        size_t visible_count = get_visible_choice_count();

                        if(selected < first)
                        {
                            state->choice_offset = selected;
                        }
                        else if((selected - first) >= visible_count)
                        {
                            state->choice_offset = (selected - visible_count) + size_t{1u};
                        }

                        invalidate();
                    }
                }

                event.handled = true;
                return;
            }

            if((key_type == keyboard_key_t::f2) || (key_type == keyboard_key_t::enter))
            {
                if(state->active)
                {
                    auto cell = *state->active;
                    emit_cell_event(on_cell_double_click, cell);

                    if(!begin_choice(cell.row, cell.column))
                    {
                        begin_edit(cell.row, cell.column);
                    }

                    event.handled = true;
                }
            }
            else if(((key_type == keyboard_key_t::down) || (key_type == keyboard_key_t::up)) || ((key_type == keyboard_key_t::left) || (key_type == keyboard_key_t::right)))
            {
                if((state->row_count == 0u) || state->column_list.empty())
                {
                    return;
                }

                grid_cell_t cell = state->active.value_or(grid_cell_t{});

                if(key_type == keyboard_key_t::down)
                {
                    cell.row = state->active ? min(state->row_count - 1u, cell.row + 1u) : 0u;
                }
                else if(key_type == keyboard_key_t::up)
                {
                    cell.row -= min(cell.row, uint64_t{1u});
                }
                else if(key_type == keyboard_key_t::left)
                {
                    cell.column -= min(cell.column, uint64_t{1u});
                }
                else
                {
                    cell.column = min(static_cast<uint64_t>(state->column_list.size()) - 1u, cell.column + 1u);
                }

                select_cell(cell.row, cell.column, state->shift, false);
                reveal_row(cell.row);

                if((state->selection_mode == grid_selection_mode_t::cell) && (cell.column < static_cast<uint64_t>(state->column_list.size())))
                {
                    size_t column = static_cast<size_t>(cell.column);
                    uint64_t left = state->column_offset[column];
                    uint64_t right = state->column_offset[column + size_t{1u}];
                    auto layout = get_layout();
                    uint64_t width = static_cast<uint64_t>(min(layout.body_width, static_cast<double>(right)));

                    if((left < state->horizontal_offset) || ((right - left) >= width))
                    {
                        set_horizontal_scroll_offset(left);
                    }
                    else if(right > (state->horizontal_offset + width))
                    {
                        set_horizontal_scroll_offset(right - width);
                    }
                }
            }
        }
        else if(event.type == control_input_type_t::key_up)
        {
            const auto &key = event.key;

            if(key == U"Control")
            {
                state->ctrl = false;
            }
            else if(key == U"Shift")
            {
                state->shift = false;
            }
        }
        else if(event.type == control_input_type_t::focus_out)
        {
            close_choice_popup();
            cancel_edit();
            state->ctrl = false;
            state->shift = false;
        }
    }

    shared_ptr<const drawing_image> grid::get_row_icon(uint64_t) const
    {
        return {};
    }

    void grid::render_cell(render_context &context, const grid_cell_render_t &cell) const
    {
        if(state->renderer)
        {
            state->renderer(context, cell);
            return;
        }

        auto rectangle = context.get_inset_rectangle(cell.rectangle, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
        auto icon = (cell.cell.column == 0u) ? get_row_icon(cell.cell.row) : shared_ptr<const drawing_image>{};

        if(icon)
        {
            double size = max(0.0, min(cell.rectangle.width, cell.rectangle.height) - (implementation::ICON_PADDING * 2.0));

            if(size > 0.0)
            {
                context.draw_image(*icon, {cell.rectangle.left + implementation::ICON_PADDING, cell.rectangle.top + implementation::ICON_PADDING, size, size});
                rectangle.left += size + implementation::ICON_PADDING;
                rectangle.width = max(0.0, rectangle.width - (size + implementation::ICON_PADDING));
            }
        }

        context.draw_text(get_value_text(cell.value), get_font(), rectangle, context.get_foreground(*this));
    }

    void grid::render_scrollbar(render_context &context, const render_rectangle_t &rectangle, bool vertical) const
    {
        auto geometry = get_scrollbar_geometry(vertical);
        geometry.track.left += rectangle.left;
        geometry.track.top += rectangle.top;
        geometry.thumb.left += rectangle.left;
        geometry.thumb.top += rectangle.top;
        context.fill(geometry.track, render_style::SCROLLBAR_TRACK_COLOR);
        context.fill(geometry.thumb, render_style::SCROLLBAR_THUMB_COLOR);
    }

    void grid::render_header_text(render_context &context, const u32string &text, const render_rectangle_t &rectangle) const
    {
        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return;
        }

        u32string display = text;

        if(context.measure(display, get_font()) > rectangle.width)
        {
            static const u32string ELLIPSIS = U"...";
            size_t first = 0u;
            size_t last = display.size();

            if(context.measure(ELLIPSIS, get_font()) > rectangle.width)
            {
                return;
            }

            while(first < last)
            {
                size_t middle = first + (((last - first) + size_t{1u}) / size_t{2u});

                if(context.measure(display.substr(0u, middle) + ELLIPSIS, get_font()) <= rectangle.width)
                {
                    first = middle;
                }
                else
                {
                    last = middle - size_t{1u};
                }
            }

            display = display.substr(0u, first) + ELLIPSIS;
        }

        context.draw_text(display, get_font(), rectangle, context.get_foreground(*this));
    }

    void grid::render(render_context &context) const
    {
        uint64_t model_generation = state->model_generation;
        auto rectangle = context.get_rectangle(*this);
        auto layout = get_layout();
        context.fill(rectangle, get_background_color());

        if(layout.header > 0.0)
        {
            context.fill({rectangle.left, rectangle.top, layout.width, layout.header}, render_style::WINDOW_BACKGROUND_COLOR);
            context.draw_line(rectangle.left, rectangle.top + layout.header, rectangle.left + layout.width, rectangle.top + layout.header, render_style::ITEM_LIST_OUTLINE_COLOR);
        }

        context.push_clip({rectangle.left, rectangle.top, layout.body_width, layout.header + layout.body_height});
        size_t first_column = 0u;

        if(!state->column_list.empty())
        {
            auto found = upper_bound(state->column_offset.begin(), state->column_offset.end(), state->horizontal_offset);
            first_column = (found == state->column_offset.begin()) ? 0u : static_cast<size_t>((found - state->column_offset.begin()) - 1);
        }

        for(size_t column = first_column;((state->model_generation == model_generation) && (column < state->column_list.size())) && (layout.header > 0.0);column++)
        {
            double left = rectangle.left + get_relative_coordinate(state->column_offset[column], state->horizontal_offset);

            if(left >= (rectangle.left + layout.body_width))
            {
                break;
            }

            render_rectangle_t cell{left, rectangle.top, static_cast<double>(state->column_list[column].width), layout.header};
            context.fill(cell, (state->header_hover == static_cast<int64_t>(column)) ? render_style::HOVERED_ITEM_BACKGROUND_COLOR : render_style::WINDOW_BACKGROUND_COLOR);
            context.outline(cell, render_style::ITEM_LIST_OUTLINE_COLOR);
            context.push_clip(cell);
            render_header_text(context, state->column_list[column].text, context.get_inset_rectangle(cell, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING));
            context.pop_clip();
        }

        context.push_clip({rectangle.left, rectangle.top + layout.header, layout.body_width, layout.body_height});
        double top = rectangle.top + layout.header;

        for(uint64_t row = state->scroll_offset;((state->model_generation == model_generation) && (row < state->row_count)) && (top < ((rectangle.top + layout.header) + layout.body_height));row++)
        {
            if(state->selection_mode == grid_selection_mode_t::row)
            {
                if(get_cell_selected(row, 0u))
                {
                    context.fill({rectangle.left, top, layout.body_width, static_cast<double>(state->row_height)}, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
                }
                else if(state->hover && (state->hover->row == row))
                {
                    context.fill({rectangle.left, top, layout.body_width, static_cast<double>(state->row_height)}, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
                }
            }

            for(size_t column = first_column;(state->model_generation == model_generation) && (column < state->column_list.size());column++)
            {
                double left = rectangle.left + get_relative_coordinate(state->column_offset[column], state->horizontal_offset);

                if(left >= (rectangle.left + layout.body_width))
                {
                    break;
                }

                grid_cell_t address{row, static_cast<uint64_t>(column)};
                grid_cell_render_t cell{address, {left, top, static_cast<double>(state->column_list[column].width), static_cast<double>(state->row_height)}, read_cell_value(row, static_cast<uint64_t>(column)), get_cell_selected(row, static_cast<uint64_t>(column)), state->hover && ((*state->hover) == address), state->edit_cell && ((*state->edit_cell) == address)};

                if(state->model_generation != model_generation)
                {
                    break;
                }

                context.push_clip(cell.rectangle);

                if((state->selection_mode == grid_selection_mode_t::cell) && (cell.selected || cell.hovered))
                {
                    context.fill(cell.rectangle, cell.selected ? render_style::SELECTED_ITEM_BACKGROUND_COLOR : render_style::HOVERED_ITEM_BACKGROUND_COLOR);
                }

                if(cell.editing)
                {
                    context.fill(cell.rectangle, get_background_color());
                    state->editor.render_text(context, context.get_inset_rectangle(cell.rectangle, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING), context.get_foreground(*this));
                    context.outline(cell.rectangle, render_style::FOCUSED_OUTLINE_COLOR);
                }
                else
                {
                    render_cell(context, cell);
                }

                context.pop_clip();
            }

            top += static_cast<double>(state->row_height);
        }

        context.pop_clip();
        context.pop_clip();

        if(state->model_generation != model_generation)
        {
            return;
        }

        if(layout.vertical)
        {
            render_scrollbar(context, rectangle, true);
        }

        if(layout.horizontal)
        {
            render_scrollbar(context, rectangle, false);
        }

        context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
    }

    void grid::render_overlay(render_context &context) const
    {
        if(state->choice_cell && !state->choice_list.empty())
        {
            auto rectangle = context.get_rectangle(*this);
            auto popup = get_choice_popup_rectangle();
            popup.left += rectangle.left;
            popup.top += rectangle.top;
            context.fill(popup, render_style::WINDOW_BACKGROUND_COLOR);
            context.push_clip(popup);
            double row_height = static_cast<double>(state->row_height);
            uint32_t foreground = context.get_foreground(*this);
            size_t offset = get_choice_offset();
            size_t visible_count = get_visible_choice_count();

            for(size_t row = 0u;row < visible_count;row++)
            {
                size_t index = offset + row;
                render_rectangle_t cell{popup.left, popup.top + (static_cast<double>(row) * row_height), popup.width, row_height};

                if(cell.top >= (popup.top + popup.height))
                {
                    break;
                }

                if(static_cast<int64_t>(index) == state->choice_hover)
                {
                    context.fill(cell, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
                }

                context.draw_text(get_value_text(state->choice_list[index]), get_font(), context.get_inset_rectangle(cell, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING), foreground);
            }

            context.pop_clip();
            context.outline(popup, render_style::ITEM_LIST_OUTLINE_COLOR);
        }
    }

    void grid::set_visible(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(!value)
        {
            end_scrollbar_drag();
            cancel_edit();
            state->hover.reset();
            state->pressed.reset();
        }

        selection_control::set_visible(value);
    }

    void grid::set_enabled(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(!value)
        {
            end_scrollbar_drag();
            cancel_edit();
            state->hover.reset();
            state->pressed.reset();
        }

        selection_control::set_enabled(value);
    }

    void grid::refresh_layout()
    {
        auto retained_owner = get_retained_owner();
        selection_control::refresh_layout();
        end_scrollbar_drag();
        clamp_view();
        refresh_editor_viewport();
    }

    void grid::notify_selection_changed(const vector<grid_cell_t> &previous, int64_t previous_index)
    {
        auto retained_owner = get_retained_owner();
        state->create_selection_notification(*this, previous, previous_index)();
    }

    void grid::reveal_row(uint64_t index)
    {
        uint64_t count = get_row_count();

        if(index >= count)
        {
            return;
        }

        auto retained = get_retained_owner();
        uint64_t visible_count = get_visible_row_count();
        uint64_t first = get_scroll_offset();

        if(index < first)
        {
            set_scroll_offset(index);
        }
        else if((index - first) >= visible_count)
        {
            set_scroll_offset((index - visible_count) + uint64_t{1u});
        }
    }
}