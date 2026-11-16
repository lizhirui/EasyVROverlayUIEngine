#pragma once

#include "file_dialog_window.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace easyvrui
{
    class messagebox_window;

    class file_save_dialog_window : public file_dialog_window
    {
        private:
            std::filesystem::path overwrite_candidate;
            std::filesystem::file_time_type overwrite_write_time{};
            uintmax_t overwrite_size = 0u;
            bool confirm_overwrite = true;
            bool overwrite_approved = false;
            std::shared_ptr<messagebox_window> overwrite_dialog;
            std::shared_ptr<uint8_t> overwrite_lifetime = std::make_shared<uint8_t>(0u);
            uint64_t closing_subscription = 0u;
            uint64_t hidden_subscription = 0u;
            uint64_t disposed_subscription = 0u;
            std::u32string default_extension;

            void overwrite_dialog_closed(const std::shared_ptr<messagebox_window> &confirmation);
            void show_overwrite_confirmation(const std::filesystem::path &value);

        protected:
            void reset_file_choice() override;
            std::filesystem::path prepare_file_path(const std::filesystem::path &value) const override;
            bool accept_file_path(const std::filesystem::path &value) override;

        public:
            explicit file_save_dialog_window(const std::u32string &name);
            ~file_save_dialog_window() override;
            const std::u32string &get_default_extension() const;
            void set_default_extension(const std::u32string &value);
            bool get_confirm_overwrite() const;
            void set_confirm_overwrite(bool value);
    };
}