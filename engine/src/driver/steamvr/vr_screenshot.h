#pragma once

#include "common/screenshot_target.h"
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class graphics_renderer;

struct screenshot_image_t
{
    uint32_t width = 0u;
    uint32_t height = 0u;
    std::vector<uint8_t> bgra_data;
    screenshot_target_t target = screenshot_target_t::global;
};

class vr_screenshot
{
    private:
        friend class screenshot_probe;
        friend class screenshot_toast_probe;
        class implementation;
        using acquire_t = std::function<void *(void *)>;
        using release_t = std::function<void(void *)>;
        graphics_renderer &renderer;
        acquire_t acquire;
        release_t release;
        std::unique_ptr<implementation> state;
        screenshot_target_t requested = screenshot_target_t::none;
        std::shared_ptr<void> requested_texture;
        uint64_t requested_device_generation = 0u;
        std::chrono::steady_clock::time_point next_global_capture{};

        static void *acquire_mirror_texture(void *device);
        static void release_mirror_texture(void *texture);
        void discard_outdated_device(uint64_t generation);
        vr_screenshot(graphics_renderer &renderer, acquire_t acquire, release_t release);

    public:
        explicit vr_screenshot(graphics_renderer &renderer);
        ~vr_screenshot();
        vr_screenshot(const vr_screenshot &) = delete;
        vr_screenshot &operator=(const vr_screenshot &) = delete;
        void request_capture();
        void request_window_capture(std::shared_ptr<void> texture);
        bool get_global_capture_pending() const;
        void cancel_capture();
        std::optional<screenshot_image_t> update(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
};