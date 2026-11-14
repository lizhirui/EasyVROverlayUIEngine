#include "messagebox.h"
#include "internal/control_access.h"
#include "common/text_encoding.h"
#include "common/error.h"
#include "control/image.h"
#include "driver/shell/shell_catalog.h"
#include "control/button.h"
#include "control/control_collection.h"
#include "control/textbox.h"
#include "control/text_editor.h"
#include "common/grapheme_map.h"
#include "common/value.h"
#include "core/ui_runtime.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include "localization/language_pack.h"
#include <magic_enum/magic_enum.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace easyvr
{
    using namespace std;

    class messagebox::message_view : public textbox
    {
        protected:
            void render(render_context &context) const override
            {
                const auto *text_layout = get_editor();
                auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, text_layout->get_trailing_width() + render_style::TEXT_HORIZONTAL_PADDING);

                if(!get_vertical_scrollbar_visible() && !get_horizontal_scrollbar_visible())
                {
                    size_t line_count = static_cast<size_t>(count(get_text().begin(), get_text().end(), U'\n')) + size_t{1u};
                    double content_height = static_cast<double>(line_count) * text_layout->get_line_height();
                    double offset = max(0.0, (inside.height - content_height) * 0.5);
                    inside.top += offset;
                    inside.height -= offset;
                }

                text_layout->render_text(context, inside, context.get_foreground(*this));
            }

        public:
            explicit message_view(const u32string &name) : textbox(name)
            {
                set_multiline(true);
                set_read_only(true);
                set_background_color(0u);
            }

            bool is_focusable() const override
            {
                return false;
            }

            virtual double get_text_line_height() const
            {
                return get_editor()->get_line_height();
            }

            virtual void reset_scroll_position()
            {
                auto *message_editor = get_editor();
                message_editor->scroll_by(-control_access::get_scroll_x(*message_editor), -control_access::get_scroll_y(*message_editor));
            }
    };

    void messagebox::button_action_click(const u32string &result)
    {
        close(convert_u32str_to_str(result));
    }

    void messagebox::clear_button_list()
    {
        for(const auto &item : button_list)
        {
            item->on_click.clear();
            get_control_list().remove(*item);
        }

        button_list.clear();
    }

    uint64_t messagebox::get_required_width(size_t button_count)
    {
        constexpr uint64_t ACTION_STRIDE = ACTION_WIDTH + ACTION_GAP;
        constexpr uint64_t CONTENT_PADDING = CONTENT_MARGIN * 2u;
        constexpr uint64_t MAXIMUM_BUTTON_COUNT = (numeric_limits<uint64_t>::max() - CONTENT_PADDING) / ACTION_STRIDE;

        if(button_count > MAXIMUM_BUTTON_COUNT)
        {
            throw length_error("messagebox button layout exceeds uint64_t geometry");
        }

        return (static_cast<uint64_t>(button_count) * ACTION_STRIDE) + CONTENT_PADDING;
    }

    messagebox::messagebox(const u32string &name) : dialog_window(name)
    {
        set_title(language_pack::get_current().get_text(U"dialog_message"));
        set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
        icon_image = make_shared<image>(U"icon");
        icon_image->set_visible(false);
        get_control_list().add(icon_image);
        message_body = make_shared<message_view>(U"message");
        message_body->set_rect(rectangle_t{CONTENT_MARGIN, MESSAGE_TOP, WINDOW_WIDTH - (CONTENT_MARGIN * 2u), MESSAGE_HEIGHT});
        get_control_list().add(message_body);
        set_button_list({messagebox_button_t{U"ok", language_pack::get_current().get_text(U"dialog_ok")}});

        on_size_changed += [this](control_base &, event_data_t &)
        {
            refresh_message_layout();
        };

        message_body->on_font_changed += [this](control_base &, event_data_t &)
        {
            refresh_message_layout();
        };
    }

    messagebox::~messagebox()
    {
        on_size_changed.clear();
        message_body->on_font_changed.clear();

        for(const auto &item : button_list)
        {
            item->on_click.clear();
        }
    }

    const u32string &messagebox::get_message() const
    {
        return message;
    }

    void messagebox::set_message(const u32string &value)
    {
        if(message == value)
        {
            return;
        }

        message = value;
        refresh_message_layout();
    }

    const vector<messagebox_button_t> &messagebox::get_button_list() const
    {
        return option_list;
    }

    void messagebox::set_button_list(const vector<messagebox_button_t> &value)
    {
        if(value.empty())
        {
            throw invalid_argument("messagebox requires at least one button");
        }

        unordered_set<u32string> result_set;

        for(const auto &option : value)
        {
            if((option.result.empty() || option.text.empty()) || !result_set.insert(option.result).second)
            {
                throw invalid_argument("messagebox button result and text must be nonempty, with unique results");
            }
        }

        uint64_t required_width = get_required_width(value.size());
        clear_button_list();
        option_list = value;
        uint64_t width = max(WINDOW_WIDTH, required_width);
        set_size(width, get_rect().height);
        uint64_t left = ((width - CONTENT_MARGIN) - (static_cast<uint64_t>(value.size()) * (ACTION_WIDTH + ACTION_GAP))) + ACTION_GAP;

        for(size_t index = 0u;index < value.size();index++)
        {
            auto action = make_shared<button>(U"button_" + convert_str_to_u32str(to_string(index)));
            action->set_rect(rectangle_t{left + (static_cast<uint64_t>(index) * (ACTION_WIDTH + ACTION_GAP)), ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
            action->set_text(value[index].text);
            get_control_list().add(action);
            u32string result = value[index].result;

            action->on_click += [this, result](control_base &, event_data_t &)
            {
                button_action_click(result);
            };

            button_list.push_back(action);
        }

        refresh_message_layout();
    }

    u32string messagebox::wrap_message(double width) const
    {
        static constexpr u32string_view NO_BREAK_BEFORE = U"、。，．：；！？）)]}〉》」』】〕〗〙〛’”％‰℃";
        static constexpr u32string_view NO_BREAK_AFTER = U"（(［[｛{〈《「『【〔〖〘〚‘“";
        u32string result;
        result.reserve(message.size());
        grapheme_map boundary(message);
        const auto &boundary_list = boundary.get_boundary_list();
        const auto &font = message_body->get_font();
        size_t begin = 0u;

        while((begin + size_t{1u}) < boundary_list.size())
        {
            size_t paragraph_end = begin;

            while((paragraph_end + size_t{1u}) < boundary_list.size())
            {
                char32_t character = message[static_cast<size_t>(boundary_list[paragraph_end])];

                if((character == U'\r') || (character == U'\n'))
                {
                    break;
                }

                paragraph_end++;
            }

            while(begin < paragraph_end)
            {
                size_t lower = begin;
                size_t upper = begin + size_t{1u};
                size_t offset = static_cast<size_t>(boundary_list[begin]);

                while(upper <= paragraph_end)
                {
                    auto candidate = message.substr(offset, static_cast<size_t>(boundary_list[upper]) - offset);

                    if(get_runtime().measure(candidate, font) > width)
                    {
                        upper--;
                        break;
                    }

                    lower = upper;

                    if(upper == paragraph_end)
                    {
                        break;
                    }

                    upper += min(upper - begin, paragraph_end - upper);
                }

                while(lower < upper)
                {
                    size_t middle = lower + (((upper - lower) + size_t{1u}) / size_t{2u});
                    auto candidate = message.substr(offset, static_cast<size_t>(boundary_list[middle]) - offset);

                    if(get_runtime().measure(candidate, font) <= width)
                    {
                        lower = middle;
                    }
                    else
                    {
                        upper = middle - size_t{1u};
                    }
                }

                size_t line_end = max(begin + size_t{1u}, lower);

                if(line_end < paragraph_end)
                {
                    for(size_t index = line_end;index > begin;index--)
                    {
                        char32_t character = message[static_cast<size_t>(boundary_list[index - size_t{1u}])];

                        if((((character == U' ') || (character == U'\t')) || ((character == U'/') || (character == U'\\'))) || ((character == U'-') || (character == U'_')))
                        {
                            line_end = index;
                            break;
                        }
                    }
                }

                while(((line_end > (begin + size_t{1u})) && (line_end < paragraph_end)) && ((NO_BREAK_BEFORE.find(message[static_cast<size_t>(boundary_list[line_end])]) != u32string_view::npos) || (NO_BREAK_AFTER.find(message[static_cast<size_t>(boundary_list[line_end - size_t{1u}])]) != u32string_view::npos)))
                {
                    line_end--;
                }

                result.append(message, offset, static_cast<size_t>(boundary_list[line_end]) - offset);
                begin = line_end;

                if(begin < paragraph_end)
                {
                    result += U'\n';
                }
            }

            if((paragraph_end + size_t{1u}) >= boundary_list.size())
            {
                break;
            }

            result += U'\n';
            begin = paragraph_end + size_t{1u};
        }

        return result;
    }

    void messagebox::refresh_message_layout()
    {
        if(refreshing_layout)
        {
            return;
        }

        refreshing_layout = true;

        try
        {
            uint64_t width = max(get_rect().width, get_required_width(button_list.size()));
            uint64_t left = CONTENT_MARGIN + ((icon == messagebox_icon_t::none) ? uint64_t{0u} : (ICON_SIZE + ICON_GAP));
            uint64_t body_width = (width - CONTENT_MARGIN) - left;
            bool vertical = false;
            bool horizontal = false;
            double required_height = 0.0;
            u32string wrapped;

            while(true)
            {
                double text_width = max(1.0, ((static_cast<double>(body_width) - (render_style::TEXT_HORIZONTAL_PADDING * 2.0)) - render_style::TEXTBOX_TEXT_TRAILING_PADDING) - (vertical ? render_style::SCROLLBAR_WIDTH : 0.0));
                wrapped = wrap_message(text_width);
                size_t line_count = static_cast<size_t>(count(wrapped.begin(), wrapped.end(), U'\n')) + size_t{1u};
                horizontal = false;
                size_t begin = 0u;

                while(begin < wrapped.size())
                {
                    size_t end = wrapped.find(U'\n', begin);

                    if(end == u32string::npos)
                    {
                        end = wrapped.size();
                    }

                    horizontal = horizontal || (get_runtime().measure(wrapped.substr(begin, end - begin), message_body->get_font()) > text_width);
                    begin = end + size_t{1u};
                }

                required_height = (static_cast<double>(line_count) * message_body->get_text_line_height()) + (horizontal ? render_style::SCROLLBAR_WIDTH : 0.0);

                if(!vertical && (required_height > static_cast<double>(MAXIMUM_MESSAGE_HEIGHT)))
                {
                    vertical = true;
                    continue;
                }

                break;
            }

            uint64_t body_height = max(MESSAGE_HEIGHT, convert_to_coordinate(ceil(min(required_height, static_cast<double>(MAXIMUM_MESSAGE_HEIGHT)))));
            uint64_t action_top = (MESSAGE_TOP + body_height) + MESSAGE_ACTION_GAP;
            set_size(width, (action_top + ACTION_HEIGHT) + BOTTOM_MARGIN);
            message_body->set_rect(rectangle_t{left, MESSAGE_TOP, body_width, body_height});
            message_body->set_vertical_scrollbar_visible(vertical);
            message_body->set_horizontal_scrollbar_visible(horizontal);
            message_body->set_text(wrapped);
            message_body->reset_scroll_position();
            uint64_t icon_offset = (required_height <= static_cast<double>(MESSAGE_HEIGHT)) ? ((MESSAGE_HEIGHT - ICON_SIZE) / size_t{2u}) : uint64_t{0u};
            icon_image->set_rect(rectangle_t{CONTENT_MARGIN, MESSAGE_TOP + icon_offset, ICON_SIZE, ICON_SIZE});
            uint64_t action_left = ((width - CONTENT_MARGIN) - (static_cast<uint64_t>(button_list.size()) * (ACTION_WIDTH + ACTION_GAP))) + ACTION_GAP;

            for(size_t index = 0u;index < button_list.size();index++)
            {
                button_list[index]->set_rect(rectangle_t{action_left + (static_cast<uint64_t>(index) * (ACTION_WIDTH + ACTION_GAP)), action_top, ACTION_WIDTH, ACTION_HEIGHT});
            }
        }
        catch(...)
        {
            refreshing_layout = false;
            throw;
        }

        refreshing_layout = false;
    }

    messagebox_icon_t messagebox::get_message_icon() const
    {
        return icon;
    }

    void messagebox::set_icon(messagebox_icon_t value)
    {
        shell_dialog_icon_t system_icon = shell_dialog_icon_t::information;

        switch(value)
        {
            case messagebox_icon_t::none:
            {
                break;
            }

            case messagebox_icon_t::information:
            {
                break;
            }

            case messagebox_icon_t::warning:
            {
                system_icon = shell_dialog_icon_t::warning;
                break;
            }

            case messagebox_icon_t::error:
            {
                system_icon = shell_dialog_icon_t::error;
                break;
            }

            case messagebox_icon_t::question:
            {
                system_icon = shell_dialog_icon_t::question;
                break;
            }

            default:
            {
                REQUIRE(false, error_key_t::candidate_index_invalid);
            }
        }

        if(value != messagebox_icon_t::none)
        {
            icon_image->set_source(shell_catalog::get_dialog_icon(system_icon, static_cast<uint32_t>(ICON_SIZE)));
        }
        else
        {
            icon_image->set_source({});
        }

        icon = value;
        icon_image->set_visible(value != messagebox_icon_t::none);
        refresh_message_layout();
    }

    void messagebox::set_button_set(messagebox_button_set_t value)
    {
        vector<messagebox_result_t> result_list;

        switch(value)
        {
            case messagebox_button_set_t::ok:
            {
                result_list = {messagebox_result_t::ok};
                break;
            }

            case messagebox_button_set_t::ok_cancel:
            {
                result_list = {messagebox_result_t::ok, messagebox_result_t::cancel};
                break;
            }

            case messagebox_button_set_t::yes_no:
            {
                result_list = {messagebox_result_t::yes, messagebox_result_t::no};
                break;
            }

            case messagebox_button_set_t::yes_no_cancel:
            {
                result_list = {messagebox_result_t::yes, messagebox_result_t::no, messagebox_result_t::cancel};
                break;
            }

            case messagebox_button_set_t::retry_cancel:
            {
                result_list = {messagebox_result_t::retry, messagebox_result_t::cancel};
                break;
            }

            case messagebox_button_set_t::abort_retry_ignore:
            {
                result_list = {messagebox_result_t::abort, messagebox_result_t::retry, messagebox_result_t::ignore};
                break;
            }

            default:
            {
                REQUIRE(false, error_key_t::candidate_index_invalid);
            }
        }

        vector<messagebox_button_t> option;

        for(const auto &result : result_list)
        {
            u32string name = convert_str_to_u32str(string(magic_enum::enum_name(result)));
            option.push_back(messagebox_button_t{name, language_pack::get_current().get_text(U"dialog_" + name)});
        }

        set_button_list(option);
    }

    messagebox_result_t messagebox::get_result_enum() const
    {
        const auto &result = get_dialog_result();

        if(!result.is_string())
        {
            return messagebox_result_t::none;
        }

        return magic_enum::enum_cast<messagebox_result_t>(result.get_ref<const string &>()).value_or(messagebox_result_t::none);
    }

    const shared_ptr<dialog_future> &messagebox::get_result_future() const
    {
        return result_future;
    }

    shared_ptr<dialog_future> messagebox::show_dialog(window &owner_window)
    {
        result_future = dialog_window::show_dialog(owner_window);
        return result_future;
    }

    shared_ptr<messagebox> messagebox::show(window &owner, const u32string &message, const u32string &title, messagebox_button_set_t button_set, messagebox_icon_t icon)
    {
        auto dialog = make_shared<messagebox>(U"messagebox");
        dialog->set_message(message);

        if(!title.empty())
        {
            dialog->set_title(title);
        }

        dialog->set_button_set(button_set);
        dialog->set_icon(icon);
        dialog->show_dialog(owner);
        return dialog;
    }
}