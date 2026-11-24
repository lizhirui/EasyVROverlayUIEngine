#pragma once

#include "desktop_window_ui.h"
#include "desktop_configuration.h"
#include "desktop_language.h"
#include "driver/desktop_status.h"
#include <easyvrui.h>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

class desktop_window : public desktop_window_ui
{
    private:
        static constexpr double WINDOW_DISTANCE = 1.2;
        static constexpr uint64_t GRID_COLUMN_PITCH = 186u;
        static constexpr uint64_t GRID_ROW_PITCH = 154u;
        static constexpr uint64_t TILE_WIDTH = 166u;
        static constexpr uint64_t TILE_HEIGHT = 144u;
        static constexpr uint64_t NETWORK_REFRESH_SECOND = 5u;
        static constexpr uint32_t COLOR_ERROR = 0xff9c9cffu;
        desktop_configuration configuration;
        std::chrono::steady_clock::time_point next_network_refresh{};
        desktop_status::network_state_t network_state = desktop_status::network_state_t::unknown;
        desktop_language language;
        bool removal_mode = false;
        bool administrator_mode = false;
        bool administrator = false;

        std::u32string get_network_text() const;
        void bind_design_control();
        void layout_app_tile_list();
        void create_app_tile(const std::filesystem::path &manifest_path, const easyvrui::application_entry_t &entry, uint64_t index);
        void reload_application_list();
        void launch_manifest(const std::filesystem::path &manifest_path, const std::u32string &name);
        void set_removal_mode(bool value);
        void set_administrator_mode(bool value);
        void remove_user_application(const std::filesystem::path &manifest_path);
        void select_application_to_add();
        void show_application_error(const std::u32string &text);
        void button_refresh_click(easyvrui::event_args_t &event);
        void desktop_window_shown(easyvrui::control_base &source, easyvrui::event_args_t &event);

    public:
        explicit desktop_window(const std::u32string &name, desktop_configuration config = desktop_configuration{});
        ~desktop_window() override;
        virtual void update_status();
};