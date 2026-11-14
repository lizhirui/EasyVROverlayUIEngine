#pragma once

#include "file_dialog.h"
#include <filesystem>
#include <string>

namespace easyvr
{
    class file_open_dialog : public file_dialog
    {
        protected:
            ENGINE_INTERFACE_API bool accept_file_path(const std::filesystem::path &value) override;

        public:
            ENGINE_INTERFACE_API explicit file_open_dialog(const std::u32string &name);
    };
}