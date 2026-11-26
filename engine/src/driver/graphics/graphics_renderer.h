#pragma once

#include "core/service_runtime.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

using std::shared_ptr;
using std::unique_ptr;
using std::vector;
struct screen_info_t;
class screen_helper_client;

struct gpu_surface_t
{
    shared_ptr<void> texture;
    uint64_t revision = 0u;
    uint64_t generation = 0u;
};

struct screen_state_t
{
    uint64_t window = 0u;
    uint64_t screen_id = 0u;
    bool available = false;
    int32_t error_code = 0;
    size_t width = 0u;
    size_t height = 0u;
    double capture_frame_rate = 0.0;
    double render_frame_rate = 0.0;
};

class graphics_renderer
{
    private:
        friend class graphics_recovery_probe;
        friend class screen_capture;
        friend class vr_screenshot;
        friend class screenshot_probe;
        class implementation;
        unique_ptr<implementation> state;
        unique_ptr<screen_capture> capture;

        shared_ptr<void> get_capture_device() const;

    public:
        enum class device_mode_t
        {
            hardware,
            software
        };

        static constexpr int32_t AUTOMATIC_ADAPTER = -1;

        explicit graphics_renderer(int32_t adapter = AUTOMATIC_ADAPTER, device_mode_t mode = device_mode_t::hardware);
        graphics_renderer(const graphics_renderer &) = delete;
        ~graphics_renderer();
        graphics_renderer &operator=(const graphics_renderer &) = delete;
        bool prepare_frame(const service_frame_t *frame = nullptr);
        void check_device();
        void flush_command_list();
        uint64_t get_device_generation() const;
        gpu_surface_t &get_surface(const window_surface_t &item);
        shared_ptr<void> get_rendered_texture(uint64_t window) const;
        void record_window_submission(uint64_t window);
        void discard(uint64_t window);
        size_t get_byte_count() const;
        shared_ptr<void> create_texture(size_t width, size_t height, const vector<uint8_t> &pixel_data);
        vector<uint8_t> read_back(const gpu_surface_t &surface);
        vector<screen_state_t> take_screen_state_list();
        vector<screen_info_t> get_screen_list() const;
        shared_ptr<screen_helper_client> get_screen_helper() const;
        bool get_screen_helper_active() const;
        bool send_screen_pointer(uint64_t screen_id, double horizontal, double vertical, std::string_view action, int64_t steps, bool horizontal_scroll);
        bool send_screen_keyboard(uint64_t screen_id, const desktop_keyboard_command_t &command, std::string_view value);
};