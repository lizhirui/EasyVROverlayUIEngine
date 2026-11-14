#pragma once

#include <cstdint>
#include <memory>
#include <vector>

// DXGI positions are shape origins, not hotspot positions.

struct screen_pointer_shape_t
{
    uint32_t type = 0u;
    uint32_t width = 0u;
    uint32_t height = 0u;
    uint32_t pitch = 0u;
    int32_t hotspot_x = 0;
    int32_t hotspot_y = 0;
};

class screen_pointer
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit screen_pointer(const std::shared_ptr<void> &device);
        ~screen_pointer();
        int32_t update_shape(const screen_pointer_shape_t &shape, const std::vector<uint8_t> &data);
        int32_t compose_texture(const std::shared_ptr<void> &desktop, const std::shared_ptr<void> &target, int32_t left, int32_t top, uint32_t rotation, bool visible, bool desktop_changed, bool &changed);
};