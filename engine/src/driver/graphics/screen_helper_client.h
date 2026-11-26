#pragma once

#include "screen_capture.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class screen_helper_client
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit screen_helper_client(const std::shared_ptr<void> &device);
        screen_helper_client(const screen_helper_client &) = delete;
        ~screen_helper_client();
        screen_helper_client &operator=(const screen_helper_client &) = delete;
        static void configure(std::wstring pipe_name);
        static bool get_configured();
        static std::wstring get_pipe_name();
        std::vector<screen_info_t> get_screen_list();
        bool get_connected() const;
        void refresh_screen_list();
        void set_device(const std::shared_ptr<void> &device);
        void release_screen(uint64_t screen_id);
        screen_surface_t capture_screen(uint64_t screen_id);
        bool inject_pointer(uint64_t screen_id, double horizontal, double vertical, std::string_view action, int64_t steps, bool horizontal_scroll);
        bool inject_keyboard(uint64_t screen_id, const desktop_keyboard_command_t &command, std::string_view value);
        std::optional<bool> confirm_keyboard_release(uint64_t screen_id);
        std::optional<bool> confirm_pointer_release(uint64_t screen_id);
};