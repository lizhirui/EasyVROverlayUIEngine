#pragma once

#include "engine_interface_api.h"
#include "panel.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    class textbox;

    class file_address_bar : public panel
    {
        private:
            class arrow_menu;
            std::shared_ptr<textbox> editor;
            std::shared_ptr<uint8_t> breadcrumb_lifetime;
            std::filesystem::path directory;
            std::u32string computer_text;
            std::function<bool(const std::u32string &)> navigate;
            std::function<std::vector<std::filesystem::path>()> list_root;
            uint64_t focus_subscription = 0u;
            uint64_t key_subscription = 0u;
            bool editing = false;

            std::u32string get_path_text(const std::filesystem::path &path) const;
            std::u32string get_entry_name(const std::filesystem::path &path) const;
            std::vector<std::filesystem::path> get_subdirectory_path_list(const std::filesystem::path &path) const;
            void build_breadcrumb();
            void navigate_to(const std::filesystem::path &path);
            void editor_key_down(key_event_args_t &event);
            void finish_editing();

        public:
            ENGINE_INTERFACE_API file_address_bar(const std::u32string &name, std::shared_ptr<textbox> editor);
            ENGINE_INTERFACE_API ~file_address_bar() override;
            ENGINE_INTERFACE_API void configure_navigation(std::function<bool(const std::u32string &)> handler, const std::u32string &root_text = {}, std::function<std::vector<std::filesystem::path>()> root_reader = {});
            ENGINE_INTERFACE_API void set_directory(const std::filesystem::path &value);
            ENGINE_INTERFACE_API void set_rect(const rectangle_t &value) override;
            ENGINE_INTERFACE_API void start_editing();
            ENGINE_INTERFACE_API bool submit_address();
    };
}