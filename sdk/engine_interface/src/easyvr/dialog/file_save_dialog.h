#pragma once

#include "file_dialog.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace easyvr
{
    class messagebox;

    class file_save_dialog : public file_dialog
    {
        private:
            std::filesystem::path overwrite_candidate;
            std::filesystem::file_time_type overwrite_write_time{};
            uintmax_t overwrite_size = 0u;
            bool confirm_overwrite = true;
            bool overwrite_approved = false;
            std::shared_ptr<messagebox> overwrite_dialog;
            std::shared_ptr<uint8_t> overwrite_lifetime = std::make_shared<uint8_t>(0u);
            uint64_t closing_subscription = 0u;
            uint64_t hidden_subscription = 0u;
            uint64_t disposed_subscription = 0u;
            std::u32string default_extension;

            void overwrite_dialog_closed(const std::shared_ptr<messagebox> &confirmation);
            void show_overwrite_confirmation(const std::filesystem::path &value);

        protected:
            ENGINE_INTERFACE_API void reset_file_choice() override;
            ENGINE_INTERFACE_API std::filesystem::path prepare_file_path(const std::filesystem::path &value) const override;
            ENGINE_INTERFACE_API bool accept_file_path(const std::filesystem::path &value) override;

        public:
            ENGINE_INTERFACE_API explicit file_save_dialog(const std::u32string &name);
            ENGINE_INTERFACE_API ~file_save_dialog() override;
            ENGINE_INTERFACE_API const std::u32string &get_default_extension() const;
            ENGINE_INTERFACE_API void set_default_extension(const std::u32string &value);
            ENGINE_INTERFACE_API bool get_confirm_overwrite() const;
            ENGINE_INTERFACE_API void set_confirm_overwrite(bool value);
    };
}