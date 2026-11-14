#pragma once

#include "desktop_configuration.h"
#include "desktop_language.h"
#include "driver/desktop_status.h"
#include "easyvr/application_catalog.h"
#include "easyvr/control/button.h"
#include "easyvr/control/label.h"
#include "easyvr/control/scrollpanel.h"
#include "easyvr/control/window.h"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

class desktop_window : public easyvr::window
{
    private:
        static constexpr uint64_t WINDOW_WIDTH = 840u;
        static constexpr uint64_t WINDOW_HEIGHT = 630u;
        static constexpr double WINDOW_PHYSICAL_WIDTH = 0.92;
        static constexpr double WINDOW_DISTANCE = 1.2;
        static constexpr uint64_t GRID_COLUMN_COUNT = 4u;
        static constexpr uint64_t GRID_COLUMN_PITCH = 186u;
        static constexpr uint64_t GRID_ROW_PITCH = 154u;
        static constexpr uint64_t TILE_WIDTH = 166u;
        static constexpr uint64_t TILE_HEIGHT = 144u;
        static constexpr uint64_t NETWORK_REFRESH_SECOND = 5u;
        static constexpr uint32_t COLOR_DESKTOP_BACKGROUND = 0x101b2cffu;
        static constexpr uint32_t COLOR_PANEL_BACKGROUND = 0x17263affu;
        static constexpr uint32_t COLOR_ACCENT = 0x68b7ffffu;
        static constexpr uint32_t COLOR_MUTED = 0xa3bad0ffu;
        static constexpr uint32_t COLOR_ERROR = 0xff9c9cffu;
        static constexpr easyvr::rectangle_t RECTANGLE_CLOCK{24u, 64u, 476u, 36u};
        static constexpr easyvr::rectangle_t RECTANGLE_NETWORK{520u, 64u, 296u, 36u};
        static constexpr easyvr::rectangle_t RECTANGLE_HEADING{24u, 110u, 492u, 40u};
        static constexpr easyvr::rectangle_t RECTANGLE_REFRESH{690u, 108u, 126u, 42u};
        static constexpr easyvr::rectangle_t RECTANGLE_APP_PANEL{24u, 158u, 792u, 398u};
        static constexpr easyvr::rectangle_t RECTANGLE_STATUS{24u, 568u, 792u, 32u};
        desktop_configuration configuration;
        std::shared_ptr<easyvr::label> clock_label;
        std::shared_ptr<easyvr::label> network_label;
        std::shared_ptr<easyvr::label> error_label;
        std::shared_ptr<easyvr::button> refresh_button;
        std::shared_ptr<easyvr::scrollpanel> app_panel;
        std::chrono::steady_clock::time_point next_network_refresh{};
        desktop_status::network_state_t network_state = desktop_status::network_state_t::unknown;
        desktop_language language;

        std::u32string get_network_text() const;
        void create_static_control();
        void create_app_tile(const std::filesystem::path &manifest_path, const easyvr::application_entry_t &entry, uint64_t index);
        void reload_application_list();
        void launch_manifest(const std::filesystem::path &manifest_path, const std::u32string &name);
        void button_refresh_click(easyvr::event_data_t &event);
        void desktop_window_shown(easyvr::control_base &source, easyvr::event_data_t &event);

    public:
        explicit desktop_window(const std::u32string &name);
        ~desktop_window() override;
        virtual void update_status();
};