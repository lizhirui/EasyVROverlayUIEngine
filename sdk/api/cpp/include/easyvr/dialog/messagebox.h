#pragma once

#include "dialog_window.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace easyvr
{
    class button;
    class image;

    enum class messagebox_icon_t : uint32_t
    {
        none = 0u,
        error = 0x10u,
        question = 0x20u,
        warning = 0x30u,
        information = 0x40u
    };

    enum class messagebox_button_set_t : uint32_t
    {
        ok = 0u,
        ok_cancel = 1u,
        abort_retry_ignore = 2u,
        yes_no_cancel = 3u,
        yes_no = 4u,
        retry_cancel = 5u
    };

    enum class messagebox_result_t : uint32_t
    {
        none = 0u,
        ok = 1u,
        cancel = 2u,
        abort = 3u,
        retry = 4u,
        ignore = 5u,
        yes = 6u,
        no = 7u
    };

    struct messagebox_button_t
    {
        std::u32string result;
        std::u32string text;
    };

    class messagebox : public dialog_window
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
            std::shared_ptr<dialog_future> result_future;
            messagebox_icon_t icon = messagebox_icon_t::none;
            std::vector<std::shared_ptr<button>> button_list;
            std::vector<messagebox_button_t> option_list;

            std::u32string wrap_message(double width) const;
            void refresh_message_layout();
            void button_action_click(const std::u32string &result);
            void clear_button_list();

        protected:
            ENGINE_INTERFACE_API static uint64_t get_required_width(std::size_t button_count);

        public:
            ENGINE_INTERFACE_API explicit messagebox(const std::u32string &name);
            ENGINE_INTERFACE_API ~messagebox() override;
            using dialog_window::show;

            ENGINE_INTERFACE_API static std::shared_ptr<messagebox> show(window &owner, const std::u32string &message, const std::u32string &title = U"", messagebox_button_set_t button_set = messagebox_button_set_t::ok, messagebox_icon_t icon = messagebox_icon_t::information);
            ENGINE_INTERFACE_API virtual messagebox_icon_t get_message_icon() const;
            ENGINE_INTERFACE_API void set_icon(messagebox_icon_t value);
            ENGINE_INTERFACE_API messagebox_result_t get_result_enum() const;
            ENGINE_INTERFACE_API const std::shared_ptr<dialog_future> &get_result_future() const;
            ENGINE_INTERFACE_API std::shared_ptr<dialog_future> show_dialog(window &owner_window);
            ENGINE_INTERFACE_API void set_button_set(messagebox_button_set_t value);
            ENGINE_INTERFACE_API const std::u32string &get_message() const;
            ENGINE_INTERFACE_API void set_message(const std::u32string &value);
            ENGINE_INTERFACE_API const std::vector<messagebox_button_t> &get_button_list() const;
            ENGINE_INTERFACE_API void set_button_list(const std::vector<messagebox_button_t> &value);
    };
}