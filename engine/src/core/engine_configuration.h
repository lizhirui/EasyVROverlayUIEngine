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
        static constexpr char DEFAULT_LAYOUT_EXECUTABLE[] = "easyvr_layout.exe";
        static constexpr char DEFAULT_IME_EXECUTABLE[] = "easyvr_ime_english.exe";
        static constexpr char DEFAULT_LAYOUT_NAME[] = "standard_104";
        static constexpr char DEFAULT_IME_NAME[] = "english";
        uint16_t ipc_service_port;
        string access_credential;
        std::vector<input_provider_configuration_t> provider_list;

    public:
        explicit engine_configuration(const std::filesystem::path &path);
        uint16_t get_ipc_service_port() const;
        const string &get_access_credential() const;
        const std::vector<input_provider_configuration_t> &get_input_provider_list() const;
};