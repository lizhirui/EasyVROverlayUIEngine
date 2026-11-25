#pragma once

#include "designer_error.h"
#include <easyvrui.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

template <size_t button_count>
std::function<void()> bind_designer_dialog_layout(easyvrui::window &window, std::array<easyvrui::button *, button_count> button_list, uint64_t gap = 12u)
{
    static constexpr uint64_t MARGIN = 16u;
    static constexpr uint64_t TOP_MARGIN = 20u;
    static constexpr uint64_t ROW_GAP = 12u;
    const auto INITIAL = window.get_rect();
    const uint64_t INITIAL_END = button_list.front()->get_rect().top - ROW_GAP;
    const auto BUTTON = button_list.front()->get_rect();
    std::vector<std::pair<easyvrui::control *, easyvrui::rectangle_t>> content_list;

    for(auto *item : window.get_control_list().get_item_list())
    {
        if(std::ranges::find(button_list, item) == button_list.end())
        {
            content_list.emplace_back(item, item->get_rect());
        }
    }

    auto layout = [&window, button_list, gap, INITIAL, INITIAL_END, BUTTON, content_list = std::move(content_list)]()
    {
        const auto AREA = window.get_rect();
        uint64_t margin = std::min(MARGIN, AREA.width / 2u);
        uint64_t width = AREA.width - (margin * 2u);
        uint64_t top = std::min(AREA.height, TOP_MARGIN);
        uint64_t bottom = AREA.height - std::min(MARGIN, AREA.height - top);
        uint64_t footer_height = std::min(BUTTON.height, bottom - top);
        uint64_t footer_top = bottom - footer_height;
        uint64_t content_end = footer_top - std::min(ROW_GAP, footer_top - top);

        auto map_edge = [](uint64_t coordinate, uint64_t start, uint64_t size, uint64_t next_start, uint64_t next_size)
        {
            double fraction = static_cast<double>(std::clamp(coordinate, start, start + size) - start) / static_cast<double>(size);
            return next_start + convert_to_design_coordinate(fraction * static_cast<double>(next_size));
        };

        for(const auto &[item, source] : content_list)
        {
            uint64_t left = map_edge(source.left, MARGIN, INITIAL.width - (MARGIN * 2u), margin, width);
            uint64_t right = map_edge(source.left + source.width, MARGIN, INITIAL.width - (MARGIN * 2u), margin, width);
            uint64_t item_top = map_edge(source.top, TOP_MARGIN, INITIAL_END - TOP_MARGIN, top, content_end - top);
            uint64_t item_bottom = map_edge(source.top + source.height, TOP_MARGIN, INITIAL_END - TOP_MARGIN, top, content_end - top);
            item->set_rect({left, item_top, right - left, item_bottom - item_top});
        }

        uint64_t count = static_cast<uint64_t>(std::ranges::count_if(button_list, [](auto *item)
        {
            return item->get_visible();
        }));

        if(count == 0u)
        {
            return;
        }

        uint64_t spacing = std::min(gap, width / (count * 2u));
        uint64_t gap_width = (count - 1u) * spacing;
        uint64_t button_width = std::min(BUTTON.width, (width - gap_width) / count);
        uint64_t left = margin + ((width - ((count * button_width) + gap_width)) / 2u);

        for(auto *item : button_list)
        {
            if(item->get_visible())
            {
                item->set_rect({left, footer_top, button_width, footer_height});
                left += button_width + spacing;
            }
        }
    };

    layout();

    window.on_size_changed += [layout](easyvrui::control_base &, easyvrui::event_args_t &)
    {
        layout();
    };

    return layout;
}