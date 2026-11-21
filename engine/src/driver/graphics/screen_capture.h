#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using std::shared_ptr;
using std::size_t;
using std::u32string;
using std::unique_ptr;
using std::vector;
class graphics_renderer;

struct screen_info_t
{
    uint64_t screen_id = 0u;
    u32string name;
    size_t width = 0u;
    size_t height = 0u;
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
};

class screen_capture
{
    private:
        class implementation;
        unique_ptr<implementation> state;
        graphics_renderer &renderer;

    public:
        explicit screen_capture(graphics_renderer &renderer);
        screen_capture(const screen_capture &) = delete;
        ~screen_capture();
        screen_capture &operator=(const screen_capture &) = delete;
        vector<screen_info_t> get_screen_list() const;
        void refresh_screen_list();
        void release_screen(uint64_t screen_id);
        screen_surface_t capture_screen(uint64_t screen_id);
};