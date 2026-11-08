#pragma once

#include "common/error.h"
#include "language_pack.h"
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <source_location>
#include <string>

using std::exception;
using std::mutex;
using std::string;
using std::u32string;
using std::unique_ptr;

class error_language
{
    private:
        inline static mutex error_language_mutex;
        inline static unique_ptr<error_language> active_error_language;
        language_pack translation_pack;

        friend void initialize_error_language(const std::filesystem::path &directory, const u32string &language);
        friend void select_error_language(const u32string &language);
        friend string get_localized_error_message(const exception &error, const source_location &location);

    public:
        explicit error_language(std::filesystem::path directory, const u32string &language = U"en");
        string get_text(const exception &error, const source_location &location = source_location::current()) const;
        void select(const u32string &language);
};

void initialize_error_language(const std::filesystem::path &directory, const u32string &language);
void select_error_language(const u32string &language);
string get_localized_error_message(const exception &error, const source_location &location = source_location::current());