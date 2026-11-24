#pragma once

#include "common/protocol_key.h"
#include "core/input_provider_manager.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using std::string;

class engine_configuration
{
    private:
        static constexpr uint16_t DEFAULT_IPC_SERVICE_PORT = 49537u;
        static constexpr uint64_t MINIMUM_IPC_SERVICE_PORT = 1u;
        static constexpr size_t ACCESS_CREDENTIAL_BYTE_COUNT = 32u;
        static constexpr char DEFAULT_LAYOUT_EXECUTABLE[] = "easyvrui_layout.exe";
        static constexpr char DEFAULT_IME_EXECUTABLE[] = "easyvrui_ime_english.exe";
        static constexpr char DEFAULT_LAYOUT_NAME[] = "standard_104";
        static constexpr char DEFAULT_IME_NAME[] = "EasyVRUI English";
        static constexpr char DEFAULT_IME_LANGUAGE[] = "en";
        static constexpr char DEFAULT_CHINESE_IME_EXECUTABLE[] = "easyvrui_ime_chinese_pinyin.exe";
        static constexpr char DEFAULT_CHINESE_IME_NAME[] = "EasyVRUI拼音";
        static constexpr char DEFAULT_CHINESE_IME_LANGUAGE[] = "zh";
        static constexpr char DEFAULT_JAPANESE_IME_EXECUTABLE[] = "easyvrui_ime_japanese.exe";
        static constexpr char DEFAULT_JAPANESE_IME_NAME[] = "EasyVRUI日本語";
        static constexpr char DEFAULT_JAPANESE_IME_LANGUAGE[] = "ja";
        static constexpr char DEFAULT_DESKTOP_EXECUTABLE[] = "easyvrui_desktop.exe";
        uint16_t ipc_service_port;
        string access_credential;
        std::vector<input_provider_configuration_t> provider_list;
        std::filesystem::path desktop_executable;
        std::vector<std::u32string> desktop_argument_list;
        bool desktop_run_as_administrator = false;

    public:
        explicit engine_configuration(const std::filesystem::path &path, bool persist_default = true);
        uint16_t get_ipc_service_port() const;
        const string &get_access_credential() const;
        const std::vector<input_provider_configuration_t> &get_input_provider_list() const;
        const std::filesystem::path &get_desktop_executable() const;
        const std::vector<std::u32string> &get_desktop_argument_list() const;
        bool get_desktop_run_as_administrator() const;
};