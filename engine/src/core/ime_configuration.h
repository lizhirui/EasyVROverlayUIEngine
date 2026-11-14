#pragma once

#include <filesystem>
#include <string>

class ime_configuration
{
    private:
        std::filesystem::path path;
        std::u32string name;
        std::string language;

    public:
        explicit ime_configuration(const std::filesystem::path &path, const std::string &default_language);
        const std::u32string &get_name() const;
        const std::string &get_language() const;
        void set_default(const std::u32string &value, const std::string &language_value);
};