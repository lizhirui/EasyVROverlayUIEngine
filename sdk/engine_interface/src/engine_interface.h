#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <cstdint>

struct engine_interface_buffer_t
{
    uint8_t *data = nullptr;
    size_t size = 0u;
};

struct engine_interface_font_t
{
    const char32_t *family = nullptr;
    size_t family_size = 0u;
    uint64_t size = 0u;
    bool bold = false;
    bool italic = false;
};

extern "C"
{
    ENGINE_INTERFACE_API int32_t engine_interface_open(const char32_t *name, size_t name_size, void **client) noexcept;
    ENGINE_INTERFACE_API int32_t engine_interface_get_identity(void *client, engine_interface_buffer_t *result) noexcept;
    ENGINE_INTERFACE_API int32_t engine_interface_receive(void *client, engine_interface_buffer_t *result) noexcept;
    ENGINE_INTERFACE_API int32_t engine_interface_send(void *client, const uint8_t *data, size_t size) noexcept;
    ENGINE_INTERFACE_API int32_t engine_interface_measure_text(const char32_t *text, size_t count, const engine_interface_font_t *font, double *width) noexcept;
    ENGINE_INTERFACE_API int32_t engine_interface_get_text_index(const char32_t *text, size_t count, const engine_interface_font_t *font, double x, uint64_t *index) noexcept;
    ENGINE_INTERFACE_API int32_t engine_interface_get_grapheme_boundary_list(const char32_t *text, size_t count, engine_interface_buffer_t *result) noexcept;
    ENGINE_INTERFACE_API void engine_interface_shutdown(void *client) noexcept;
    ENGINE_INTERFACE_API void engine_interface_close(void *client) noexcept;
    ENGINE_INTERFACE_API void engine_interface_release_buffer(engine_interface_buffer_t *buffer) noexcept;
    ENGINE_INTERFACE_API const char *engine_interface_get_last_error() noexcept;
}