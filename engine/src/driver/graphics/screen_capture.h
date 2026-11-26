#pragma once

#include "screen_pointer.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using std::shared_ptr;
using std::size_t;
using std::u32string;
using std::unique_ptr;
using std::vector;
class graphics_renderer;
class screen_helper_client;
struct desktop_keyboard_command_t;

struct screen_info_t
{
    uint64_t screen_id = 0u;
    u32string name;
    size_t width = 0u;
    size_t height = 0u;
    int32_t left = 0;
    int32_t top = 0;
};

struct screen_surface_t
{
    shared_ptr<void> texture;
    size_t width = 0u;
    size_t height = 0u;
    uint64_t revision = 0u;
    uint64_t generation = 0u;
    int32_t error_code = 0;
    bool available = false;
    uint32_t rotation = 1u;
    screen_cursor_t cursor;
    std::chrono::steady_clock::time_point capture_time{};
};

class screen_capture
{
    private:
        class implementation;
        unique_ptr<implementation> state;
        shared_ptr<screen_helper_client> helper;
        graphics_renderer &renderer;
        uint64_t helper_device_generation = 0u;

    public:
        explicit screen_capture(graphics_renderer &renderer);
        screen_capture(const screen_capture &) = delete;
        ~screen_capture();
        screen_capture &operator=(const screen_capture &) = delete;
        vector<screen_info_t> get_screen_list() const;
        shared_ptr<screen_helper_client> get_screen_helper() const;
        void refresh_screen_list();
        void release_screen(uint64_t screen_id);
        screen_surface_t capture_screen(uint64_t screen_id);
        bool get_helper_active() const;
        bool send_pointer(uint64_t screen_id, double horizontal, double vertical, std::string_view action, int64_t steps, bool horizontal_scroll);
        bool send_keyboard(uint64_t screen_id, const desktop_keyboard_command_t &command, std::string_view value);
};