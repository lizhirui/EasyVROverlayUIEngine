#pragma once

#include "kana_decoder.h"
#include <easyvrui.h>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class rime_engine
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        rime_engine(const std::filesystem::path &resource_directory, const std::filesystem::path &user_directory, const std::string &schema_id = "easyvrui_pinyin");
        ~rime_engine();
        rime_engine(const rime_engine &) = delete;
        rime_engine &operator=(const rime_engine &) = delete;
        void set_input(const std::u32string &input);
        bool commit_composition();
        bool process_key(const easyvrui::input_event_t &event);
        bool select_candidate(size_t index);
        bool change_page(bool backward);
        input_context_t get_context() const;
        std::u32string get_commit();
        bool sync_user_data();
        void clear_composition();
        void set_ascii_mode(bool value);
        bool get_ascii_mode() const;
};