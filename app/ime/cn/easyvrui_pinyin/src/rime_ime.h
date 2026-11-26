#pragma once

#include "rime_engine.h"
#include "candidate_window.h"
#include <easyvrui.h>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

class rime_ime : public easyvrui::input_provider
{
    private:
        struct key_state_t
        {
            easyvrui::input_event_t event;
            bool consumed = false;
            bool passed_to_rime = false;
            bool direct_text = false;
        };

        rime_engine engine;
        std::shared_ptr<candidate_window> panel;
        std::unordered_map<std::u32string, key_state_t> key_state_map;

        void refresh_context();
        bool submit_commit();
        void commit_visible_composition();
        void submit_direct_text(const std::u32string &text);
        bool process_key_event(const easyvrui::input_event_t &event, easyvrui::input_event_type_t event_type);
        void reset_input(bool release_forwarded);
        void select_candidate(size_t index);
        void change_page(bool backward);
        void change_ascii_mode(bool value);

    protected:
        void process_state(easyvrui::input_ui_state_t &input_state) override;
        void process_input(easyvrui::input_event_t &event) override;
        void process_drain() override;

    public:
        rime_ime(const std::filesystem::path &resource_directory, const std::filesystem::path &user_directory, const std::string &schema_id, candidate_window_configuration_t configuration);
        ~rime_ime() override;
};