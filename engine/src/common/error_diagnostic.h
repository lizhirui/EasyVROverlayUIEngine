#pragma once

#include <cstdint>
#include <exception>
#include <source_location>
#include <string>
#include <string_view>

class error_diagnostic
{
    private:
        static constexpr char ERROR_SEPARATOR[] = ": error: ";
        static constexpr char UNKNOWN_FILE[] = "<unknown>";
        static constexpr char ERROR_KEY_UNKNOWN[] = "unknown";
        static constexpr char HEXADECIMAL_DIGIT_TABLE[] = "0123456789ABCDEF";
        static constexpr uint32_t ASCII_CONTROL_LIMIT = 0x20u;
        static constexpr uint32_t ASCII_DELETE = 0x7fu;
        static constexpr uint32_t HEXADECIMAL_DIGIT_SHIFT = 4u;
        static constexpr uint32_t HEXADECIMAL_DIGIT_MASK = 0x0fu;
        std::string file;
        uint64_t line = 0u;
        uint64_t column = 0u;
        std::string function;
        std::string condition;

        static std::string get_single_line(std::string_view value);

    public:
        explicit error_diagnostic(const std::source_location &location = std::source_location::current(), std::string_view condition = {});
        error_diagnostic(std::string file, uint64_t line, uint64_t column, std::string function, std::string condition);
        virtual ~error_diagnostic();
        const std::string &get_file() const;
        uint64_t get_line() const;
        uint64_t get_column() const;
        const std::string &get_function() const;
        const std::string &get_condition() const;
        std::string get_message(std::string_view key = {}, std::string_view detail = {}) const;
};

error_diagnostic get_error_diagnostic(const std::exception &error, const std::source_location &location = std::source_location::current());
std::string get_error_message(const std::exception &error, const std::source_location &location = std::source_location::current());