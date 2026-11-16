#include "view_state.h"
#include "easyvrui/common/error.h"
#include <array>
#include <cstdint>
#include <memory>
#include <utility>

namespace easyvrui
{
    class view_state::implementation
    {
        public:
            enum class category_t
            {
                item,
                grid,
                panel
            };

            category_t category = category_t::item;
            std::array<uint64_t, 2u> position{};
    };

    view_state::view_state() = default;
    view_state::~view_state() = default;
    view_state::view_state(const view_state &other) = default;
    view_state::view_state(view_state &&other) noexcept = default;
    view_state &view_state::operator=(const view_state &other) = default;
    view_state &view_state::operator=(view_state &&other) noexcept = default;

    bool view_state::get_empty() const
    {
        return !state;
    }

    view_state view_state::create_item(uint64_t offset)
    {
        view_state result;
        auto value = std::make_shared<implementation>();
        value->category = implementation::category_t::item;
        value->position = {offset, uint64_t{0u}};
        result.state = std::move(value);
        return result;
    }

    std::array<uint64_t, 2u> view_state::get_item_position() const
    {
        REQUIRE(state && (state->category == implementation::category_t::item), error_key_t::operation_failed);
        return state->position;
    }

    view_state view_state::create_grid(uint64_t vertical, uint64_t horizontal)
    {
        view_state result;
        auto value = std::make_shared<implementation>();
        value->category = implementation::category_t::grid;
        value->position = {vertical, horizontal};
        result.state = std::move(value);
        return result;
    }

    std::array<uint64_t, 2u> view_state::get_grid_position() const
    {
        REQUIRE(state && (state->category == implementation::category_t::grid), error_key_t::operation_failed);
        return state->position;
    }

    view_state view_state::create_panel(uint64_t horizontal, uint64_t vertical)
    {
        view_state result;
        auto value = std::make_shared<implementation>();
        value->category = implementation::category_t::panel;
        value->position = {horizontal, vertical};
        result.state = std::move(value);
        return result;
    }

    std::array<uint64_t, 2u> view_state::get_panel_position() const
    {
        REQUIRE(state && (state->category == implementation::category_t::panel), error_key_t::operation_failed);
        return state->position;
    }
}