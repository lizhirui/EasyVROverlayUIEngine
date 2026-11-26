#pragma once

#include "../document/design_document.h"
#include <filesystem>
#include <string>
#include <vector>

struct design_export_option_t
{
    std::filesystem::path directory;
    std::u32string class_name = U"form_window";
    std::u32string file_stem;
    bool create_user_file = true;
    bool create_project = false;
    std::filesystem::path sdk_directory;
    std::u32string application_id;
};

struct design_export_result_t
{
    std::vector<std::filesystem::path> written_file_list;
    std::vector<std::filesystem::path> preserved_file_list;
};

class design_exporter
{
    private:
        class implementation;

    public:
        static design_export_result_t export_python(const design_document &document, const design_export_option_t &option);
        static design_export_result_t export_cpp(const design_document &document, const design_export_option_t &option);
};