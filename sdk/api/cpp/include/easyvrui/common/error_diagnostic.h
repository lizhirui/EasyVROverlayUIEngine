#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <exception>
#include <source_location>
#include <string>
#include <string_view>
#include <system_error>

namespace easyvrui
{
    class error_diagnostic
    {
        private:
            static constexpr char ERROR_SEPARATOR[] = ": error: ";
            static constexpr char UNKNOWN_FILE[] = "<unknown>";
            static constexpr char KEY_UNKNOWN[] = "unknown";
            static constexpr char HEX_DIGIT_TABLE[] = "0123456789ABCDEF";
            static constexpr uint32_t CONTROL_CHARACTER_LIMIT = 0x20u;
            static constexpr uint32_t DELETE_CHARACTER = 0x7fu;
            static constexpr uint32_t HEX_DIGIT_SHIFT = 4u;
            static constexpr uint32_t HEX_DIGIT_MASK = 0x0fu;
            std::string file;
            uint64_t line = 0u;
            uint64_t column = 0u;
            std::string function;
            std::string condition;

            static std::string get_single_line(std::string_view value);

        public:
            ENGINE_INTERFACE_API explicit error_diagnostic(const std::source_location &location = std::source_location::current(), std::string_view condition = {});
            ENGINE_INTERFACE_API error_diagnostic(std::string file, uint64_t line, uint64_t column, std::string function, std::string condition);
            ENGINE_INTERFACE_API virtual ~error_diagnostic();
            ENGINE_INTERFACE_API const std::string &get_file() const;
            ENGINE_INTERFACE_API uint64_t get_line() const;
            ENGINE_INTERFACE_API uint64_t get_column() const;
            ENGINE_INTERFACE_API const std::string &get_function() const;
            ENGINE_INTERFACE_API const std::string &get_condition() const;
            ENGINE_INTERFACE_API std::string get_message(std::string_view key = {}, std::string_view detail = {}) const;
    };

    ENGINE_INTERFACE_API error_diagnostic get_error_diagnostic(const std::exception &error, const std::source_location &location = std::source_location::current());
    ENGINE_INTERFACE_API std::string get_error_message(const std::exception &error, const std::source_location &location = std::source_location::current());
    ENGINE_INTERFACE_API std::u32string get_user_error_message(std::string_view key = {});
    ENGINE_INTERFACE_API std::u32string get_user_error_message(const std::exception &error);
    ENGINE_INTERFACE_API std::u32string get_user_error_message(const std::error_code &error);
}