#pragma once

#include <cstddef>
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

struct screen_pointer_image_t
{
    static constexpr uint32_t MAXIMUM_EDGE = 1024u;
    static constexpr uint32_t PIXEL_BYTE_COUNT = 4u;
    uint64_t revision = 0u;
    uint32_t type = 0u;
    uint32_t width = 0u;
    uint32_t height = 0u;
    int32_t hotspot_x = 0;
    int32_t hotspot_y = 0;
    std::vector<uint8_t> rgba;
};

struct screen_cursor_t
{
    int32_t left = 0;
    int32_t top = 0;
    bool visible = false;
    std::shared_ptr<const screen_pointer_image_t> shape;
    bool embedded = false;

    bool operator==(const screen_cursor_t &other) const = default;
};

struct screen_pointer_patch_t
{
    std::shared_ptr<void> texture;
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;
};

class screen_pointer
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit screen_pointer(const std::shared_ptr<void> &device);
        ~screen_pointer();
        static uint64_t get_next_shape_revision();
        static bool is_image_valid(const screen_pointer_image_t &image, std::size_t byte_count);
        static std::shared_ptr<screen_pointer_image_t> decode_shape(const screen_pointer_shape_t &shape, const std::vector<uint8_t> &data);
        static void read_capture(void *duplication, screen_cursor_t &cursor, std::vector<uint8_t> &buffer, bool position_changed, bool visible, int32_t left, int32_t top, uint32_t shape_byte_count);
        static bool is_cursor_embedded(int32_t left, int32_t top, std::size_t width, std::size_t height);
        int32_t update_shape(const screen_pointer_shape_t &shape, const std::vector<uint8_t> &data);
        int32_t update_image(const screen_pointer_image_t &image);
        int32_t compose_patch(const std::shared_ptr<void> &desktop, int32_t left, int32_t top, uint32_t rotation, screen_pointer_patch_t &patch);
        int32_t compose_texture(const std::shared_ptr<void> &desktop, const std::shared_ptr<void> &target, int32_t left, int32_t top, uint32_t rotation, bool visible, bool desktop_changed, bool &changed);
};