#pragma once

#include "common/screenshot_target.h"
#include "driver/keyboard/desktop_keyboard_input.h"
#include <array>
#include <cstdint>

enum class screen_helper_request_type_t : uint32_t
{
    get_screen_list = 1u,
    capture_screen = 2u,
    release_screen = 3u,
    inject_pointer = 4u,
    inject_keyboard = 5u
};

enum class screen_helper_pointer_action_t : uint32_t
{
    move = 1u,
    down = 2u,
    up = 3u,
    scroll_vertical = 4u,
    scroll_horizontal = 5u,
    release = 6u
};

struct screen_helper_pointer_t
{
    screen_helper_pointer_action_t action = screen_helper_pointer_action_t::move;
    uint32_t reserved = 0u;
    double horizontal = 0.0;
    double vertical = 0.0;
    int64_t steps = 0;
};

struct screen_helper_request_t
{
    static constexpr uint32_t MAGIC = 0x45565348u;
    static constexpr uint32_t VERSION = 1u;
    static constexpr uint32_t RESET_SHARED_TEXTURE = 1u;
    static constexpr uint32_t COPY_TO_CPU = 2u;
    static constexpr uint32_t MAXIMUM_CPU_TEXTURE_DIMENSION = 16384u;
    static constexpr uint32_t PIXEL_BYTE_COUNT = 4u;
    uint32_t magic = MAGIC;
    uint32_t version = VERSION;
    screen_helper_request_type_t type = screen_helper_request_type_t::get_screen_list;
    uint32_t reserved = 0u;
    uint64_t screen_id = 0u;
    uint64_t generation = 0u;
    uint64_t revision = 0u;
    uint64_t shape_revision = 0u;
};

struct screen_helper_keyboard_t
{
    desktop_keyboard_command_t command;
    uint32_t value_size = 0u;
};

struct screen_helper_response_t
{
    uint32_t magic = screen_helper_request_t::MAGIC;
    uint32_t version = screen_helper_request_t::VERSION;
    int32_t result = 0;
    uint32_t item_count = 0u;
};

struct screen_helper_screen_t
{
    uint64_t screen_id = 0u;
    uint64_t width = 0u;
    uint64_t height = 0u;
    int64_t left = 0;
    int64_t top = 0;
    std::array<char32_t, 32u> name{};
};

struct screen_helper_frame_t
{
    uint64_t screen_id = 0u;
    uint64_t width = 0u;
    uint64_t height = 0u;
    int64_t left = 0;
    int64_t top = 0;
    uint64_t revision = 0u;
    uint64_t generation = 0u;
    uint64_t shared_handle = 0u;
    int32_t error_code = 0;
    uint32_t available = 0u;
    uint32_t rotation = 1u;
    uint32_t cursor_visible = 0u;
    uint32_t cursor_embedded = 0u;
    int64_t cursor_x = 0;
    int64_t cursor_y = 0;
    uint64_t shape_revision = 0u;
    int32_t hotspot_x = 0;
    int32_t hotspot_y = 0;
    uint32_t shape_width = 0u;
    uint32_t shape_height = 0u;
    uint32_t shape_type = 0u;
    uint32_t shape_byte_count = 0u;
    int64_t capture_time_nanosecond = 0;
    uint64_t pixel_byte_count = 0u;
};

struct screen_helper_keyboard_sync_request_t
{
    uint32_t magic = screen_helper_request_t::MAGIC;
    uint32_t version = screen_helper_request_t::VERSION;
    uint64_t window_id = 0u;
    uint32_t runtime_physical = 0u;
    uint32_t reserved = 0u;
};

struct screen_helper_keyboard_sync_response_t
{
    static constexpr uint32_t MAXIMUM_PACKET_COUNT = 512u;
    uint32_t magic = screen_helper_request_t::MAGIC;
    uint32_t version = screen_helper_request_t::VERSION;
    uint64_t window_id = 0u;
    uint64_t epoch = 0u;
    uint64_t deadline = 0u;
    uint32_t physical_mode = 0u;
    uint32_t has_requested_physical = 0u;
    uint32_t requested_physical = 0u;
    uint32_t body_reset = 0u;
    uint32_t open_desktop = 0u;
    screenshot_target_t screenshot_target = screenshot_target_t::none;
    uint32_t reset_decoder = 0u;
    uint32_t reset_key_state = 0u;
    uint32_t shortcut_only = 0u;
    uint32_t packet_count = 0u;
};

struct screen_helper_keyboard_packet_t
{
    uint64_t owner_window_id = 0u;
    uint64_t owner_epoch = 0u;
    uint64_t owner_deadline = 0u;
    uint64_t captured = 0u;
    uint32_t key = 0u;
    uint32_t scan = 0u;
    uint32_t flag_mask = 0u;
    uint32_t reserved = 0u;
    static constexpr uint32_t FLAG_DOWN = 1u << 0u;
    static constexpr uint32_t FLAG_REPEAT = 1u << 1u;
    static constexpr uint32_t FLAG_IME_SWITCH = 1u << 2u;
    static constexpr uint32_t FLAG_LANGUAGE_SWITCH = 1u << 3u;
    static constexpr uint32_t FLAG_SHIFT = 1u << 4u;
    static constexpr uint32_t FLAG_CTRL = 1u << 5u;
    static constexpr uint32_t FLAG_ALT = 1u << 6u;
    static constexpr uint32_t FLAG_WIN = 1u << 7u;
    static constexpr uint32_t FLAG_ALT_GR = 1u << 8u;
    static constexpr uint32_t FLAG_ALT_TAP = 1u << 9u;
    static constexpr uint32_t FLAG_CAPS_LOCK = 1u << 10u;
    static constexpr uint32_t FLAG_NUM_LOCK = 1u << 11u;
    static constexpr uint32_t FLAG_SHOULD_DELIVER = 1u << 12u;
    static constexpr uint32_t FLAG_RELEASE_KEY_STATE = 1u << 13u;
};