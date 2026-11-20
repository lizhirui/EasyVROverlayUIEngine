#pragma once

#include "designer_main_ui.h"
#include "design_property_map.h"
#include "design_surface.h"
#include "document/design_document.h"
#include <easyvrui.h>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>

class designer_window : public designer_main_ui
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit designer_window(const std::u32string &name);
        ~designer_window() override;
        virtual size_t get_document_count() const;
        virtual std::shared_ptr<design_document> get_active_document() const;
        virtual std::shared_ptr<design_surface> get_active_surface() const;
        virtual void create_document();
        virtual void open_document(const std::filesystem::path &path);
        virtual void save_document(const std::filesystem::path &path);
        virtual void export_document(const std::filesystem::path &directory, bool python);
        virtual void execute_command(const std::u32string &command);
        virtual bool set_selected_property(const std::u32string &name, design_property_value_t value, std::u32string &error, const std::string &field = {});
        virtual void reparent_selection(uint64_t parent_key);
        virtual void request_close_document();
};