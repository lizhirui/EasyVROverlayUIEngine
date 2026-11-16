#pragma once

#include "engine_interface_api.h"
#include <array>
#include <cstdint>
#include <memory>

namespace easyvrui
{
    class view_state
    {
        private:
            friend class item_control;
            friend class grid;
            friend class scrollpanel;
            class implementation;
            std::shared_ptr<const implementation> state;

            static view_state create_item(uint64_t offset);
            static view_state create_grid(uint64_t vertical, uint64_t horizontal);
            static view_state create_panel(uint64_t horizontal, uint64_t vertical);
            std::array<uint64_t, 2u> get_item_position() const;
            std::array<uint64_t, 2u> get_grid_position() const;
            std::array<uint64_t, 2u> get_panel_position() const;

        public:
            ENGINE_INTERFACE_API view_state();
            ENGINE_INTERFACE_API ~view_state();
            ENGINE_INTERFACE_API view_state(const view_state &other);
            ENGINE_INTERFACE_API view_state(view_state &&other) noexcept;
            ENGINE_INTERFACE_API view_state &operator=(const view_state &other);
            ENGINE_INTERFACE_API view_state &operator=(view_state &&other) noexcept;
            ENGINE_INTERFACE_API bool get_empty() const;
    };
}