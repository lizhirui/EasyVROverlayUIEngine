#pragma once

#include "engine_interface_api.h"
#include "common/error.h"
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace easyvrui
{
    class language_pack
    {
        private:
            static constexpr char32_t ENGLISH_LANGUAGE[] = U"en";
            static constexpr char LANGUAGE_FILE_EXTENSION[] = ".json";
            mutable std::mutex gate;
            std::filesystem::path directory;
            std::u32string selected_code;
            std::unordered_map<std::u32string, std::u32string> value_map;

            static std::u32string get_language_code(const std::u32string &language);
            static void require_language_value(bool condition, std::string_view expression, error_key_t key, const std::string &detail, const std::source_location &location = std::source_location::current());
            std::optional<std::unordered_map<std::u32string, std::u32string>> load_language(const std::u32string &code, bool required) const;
            language_pack();
            explicit language_pack(std::filesystem::path directory);

        public:
            ENGINE_INTERFACE_API static language_pack &get_current();
            ENGINE_INTERFACE_API static std::unique_ptr<language_pack> load_directory(const std::filesystem::path &path);
            ENGINE_INTERFACE_API void select_language(const std::u32string &language);
            ENGINE_INTERFACE_API std::string get_code() const;
            ENGINE_INTERFACE_API std::vector<std::u32string> get_available_locale_list() const;
            ENGINE_INTERFACE_API std::vector<std::u32string> get_key_list() const;
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API std::optional<std::u32string> find_text(const std::u32string &key) const;
            ENGINE_INTERFACE_API std::u32string get_text(const std::u32string &key) const;
            ENGINE_INTERFACE_API std::string get_message(const std::string &key, const std::vector<std::string> &argument_list) const;
    };
}