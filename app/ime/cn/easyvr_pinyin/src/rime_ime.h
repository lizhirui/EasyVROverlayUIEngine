#pragma once

#include "rime_engine.h"
#include "candidate_window.h"
#include "easyvr/input/input_provider.h"
#include "easyvr/serialization/protocol_key.h"
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

class rime_ime : public easyvr::input_provider
{
    private:
        struct key_state_t
        {
            easyvr::input_event_t event;
            bool consumed = false;
            bool passed_to_rime = false;
        };

        rime_engine engine;
        std::shared_ptr<candidate_window> panel;
        std::unordered_map<std::u32string, key_state_t> key_state_map;

        void refresh_context();
        bool submit_commit();
        void commit_visible_composition();
        void submit_direct_text(const std::u32string &text);
        bool process_key_event(const easyvr::input_event_t &event, easyvr::event_type_key_t event_type);
        void reset_input(bool release_forwarded);
        void select_candidate(size_t index);
        void change_page(bool backward);
        void change_ascii_mode(bool value);

    protected:
        void process_state(easyvr::input_ui_state_t &input_state) override;
        void process_input(easyvr::input_event_t &event) override;
        void process_drain() override;

    public:
        rime_ime(const std::filesystem::path &resource_directory, const std::filesystem::path &user_directory, const std::string &schema_id, candidate_window_configuration_t configuration);
        ~rime_ime() override;
};