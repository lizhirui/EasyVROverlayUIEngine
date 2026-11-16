#pragma once

#include "dialog_window.h"
#include "../messagebox.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    class button;
    class image;

    class messagebox_window : public dialog_window
    {
        private:
            class message_view;
            static constexpr uint64_t WINDOW_WIDTH = 680u;
            static constexpr uint64_t WINDOW_HEIGHT = 320u;
            static constexpr uint64_t CONTENT_MARGIN = 36u;
            static constexpr uint64_t MESSAGE_TOP = 84u;
            static constexpr uint64_t MESSAGE_HEIGHT = 140u;
            static constexpr uint64_t ACTION_WIDTH = 120u;
            static constexpr uint64_t ACTION_GAP = 12u;
            static constexpr uint64_t ACTION_TOP = 244u;
            static constexpr uint64_t ACTION_HEIGHT = 46u;
            static constexpr uint64_t MAXIMUM_MESSAGE_HEIGHT = 480u;
            static constexpr uint64_t MESSAGE_ACTION_GAP = ACTION_TOP - (MESSAGE_TOP + MESSAGE_HEIGHT);
            static constexpr uint64_t BOTTOM_MARGIN = WINDOW_HEIGHT - (ACTION_TOP + ACTION_HEIGHT);
            static constexpr uint64_t ICON_SIZE = 48u;
            static constexpr uint64_t ICON_GAP = 24u;
            std::shared_ptr<message_view> message_body;
            std::u32string message;
            bool refreshing_layout = false;
            std::shared_ptr<image> icon_image;
            std::u32string default_button_name;
            std::u32string chosen_name;
            messagebox_icon_t icon = messagebox_icon_t::none;
            std::vector<std::shared_ptr<button>> button_list;
            std::vector<messagebox_button_t> option_list;

            std::u32string wrap_message(double width) const;
            void refresh_message_layout();
            void button_action_click(const std::u32string &result);
            void clear_button_list();

        protected:
            static uint64_t get_required_width(std::size_t button_count);

        public:
            explicit messagebox_window(const std::u32string &name);
            ~messagebox_window() override;
            using dialog_window::show;

            virtual messagebox_icon_t get_message_icon() const;
            void set_icon(messagebox_icon_t value);
            messagebox_result_t get_result_enum() const;
            void set_button_set(messagebox_button_set_t value);
            void set_default_button(messagebox_result_t value);
            void set_default_button_name(const std::u32string &value);
            const std::u32string &get_chosen_name() const;
            const std::u32string &get_message() const;
            void set_message(const std::u32string &value);
            const std::vector<messagebox_button_t> &get_button_list() const;
            void set_button_list(const std::vector<messagebox_button_t> &value);
    };
}