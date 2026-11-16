#pragma once

#include "japanese_input_engine.h"
#include "candidate_window.h"
#include <easyvrui.h>
#include <cstddef>
#include <filesystem>
#include <memory>

class japanese_ime : public easyvrui::input_provider
{
    private:
        japanese_input_engine engine;
        std::shared_ptr<candidate_window> panel;

        void submit_commit();
        void refresh_context();
        void select_candidate(size_t index);
        void change_page(bool backward);
        void change_ascii_mode(bool value);

    protected:
        void process_state(easyvrui::input_ui_state_t &input_state) override;
        void process_input(easyvrui::input_event_t &event) override;
        void process_drain() override;

    public:
        japanese_ime(const std::filesystem::path &resource_directory, const std::filesystem::path &user_directory, candidate_window_configuration_t configuration);
        ~japanese_ime() override;
};