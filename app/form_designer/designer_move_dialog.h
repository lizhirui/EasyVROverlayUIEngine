#pragma once

#include "designer_language.h"
#include "easyvr/dialog/file_save_dialog.h"
#include <filesystem>
#include <string>

class designer_move_dialog : public easyvr::file_save_dialog
{
    private:
        designer_language language;
        std::filesystem::path source_path;

    protected:
        bool accept_file_path(const std::filesystem::path &value) override;

    public:
        explicit designer_move_dialog(const std::u32string &name);
        virtual void set_source_path(const std::filesystem::path &value);
};