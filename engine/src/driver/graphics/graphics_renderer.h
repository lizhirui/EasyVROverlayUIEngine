#pragma once

#include "core/service_runtime.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

using std::shared_ptr;
using std::unique_ptr;
using std::vector;

struct gpu_surface_t
{
    shared_ptr<void> texture;
    uint64_t revision = 0u;
    uint64_t generation = 0u;
};

class graphics_renderer
{
    private:
        friend class graphics_recovery_probe;
        class implementation;
        unique_ptr<implementation> state;

    public:
        static constexpr int32_t AUTOMATIC_ADAPTER = -1;

        explicit graphics_renderer(int32_t adapter = AUTOMATIC_ADAPTER);
        graphics_renderer(const graphics_renderer &) = delete;
        ~graphics_renderer();
        graphics_renderer &operator=(const graphics_renderer &) = delete;
        bool prepare_frame();
        void check_device();
        void flush_command_list();
        uint64_t get_device_generation() const;
        gpu_surface_t &get_surface(const window_surface_t &item);
        void discard(uint64_t window);
        size_t get_byte_count() const;
        shared_ptr<void> create_texture(size_t width, size_t height, const vector<uint8_t> &pixel_data);
        vector<uint8_t> read_back(const gpu_surface_t &surface);
};
