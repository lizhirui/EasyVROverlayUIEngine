#include "discovery.h"
#include "easyvrui/localization/require.h"
#include "easyvrui/serialization/protocol_key.h"
#include "wire.h"
#include "json_encode.h"
#include "driver/process/application_environment.h"
#include "easyvrui/localization/error.h"
#include <json.hpp>
#include <Windows.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <chrono>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wire
{
    using namespace std;

    static constexpr size_t INITIAL_PATH_CAPACITY = 260u;
    static constexpr size_t PATH_CAPACITY_GROWTH = 2u;
    static constexpr size_t FRAME_READ_CHUNK_BYTE_COUNT = 16384u;
    static constexpr uint32_t PROTOCOL_VERSION = 1u;
    static constexpr uint16_t DEFAULT_SERVICE_PORT = 49537u;
    static constexpr DWORD PIPE_WAIT_MILLISECOND = 50u;
    static constexpr chrono::seconds PIPE_OPERATION_TIMEOUT{5};
    static constexpr wchar_t BOOTSTRAP_PIPE_NAME[] = L"\\\\.\\pipe\\EasyVROverlayUIEngine.Bootstrap";
    static constexpr wchar_t ENGINE_ENVIRONMENT_NAME[] = L"EASYVRUI_ENGINE";
    static constexpr wchar_t HOST_ARGUMENT_NAME[] = L"--easyvrui-host";
    static constexpr wchar_t PORT_ARGUMENT_NAME[] = L"--easyvrui-port";
    static constexpr wchar_t CREDENTIAL_ARGUMENT_NAME[] = L"--easyvrui-access-credential";
    static constexpr wchar_t FINGERPRINT_ARGUMENT_NAME[] = L"--easyvrui-public-key-fingerprint";
    static constexpr wchar_t ENGINE_FILE_NAME[] = L"easyvrui_engine.exe";
    static constexpr wchar_t DEVELOPMENT_ENGINE_DIRECTORY[] = L"build/native/bin";

    class pipe_handle
    {
        private:
            HANDLE value = INVALID_HANDLE_VALUE;

        public:
            explicit pipe_handle(HANDLE value) : value(value)
            {
            }

            pipe_handle(const pipe_handle &) = delete;
            pipe_handle &operator=(const pipe_handle &) = delete;

            ~pipe_handle()
            {
                if(value != INVALID_HANDLE_VALUE)
                {
                    CloseHandle(value);
                }
            }

            HANDLE get_handle() const
            {
                return value;
            }
    };

    static optional<wstring> get_environment_variable(const wchar_t *name)
    {
        for(;;)
        {
            DWORD required = GetEnvironmentVariableW(name, nullptr, 0u);

            if(required == 0u)
            {
                return {};
            }

            vector<wchar_t> value(static_cast<size_t>(required));
            DWORD length = GetEnvironmentVariableW(name, value.data(), static_cast<DWORD>(value.size()));

            if(static_cast<size_t>(length) < value.size())
            {
                return wstring(value.data(), static_cast<size_t>(length));
            }
        }
    }

    static string convert_to_utf8(const wstring &value)
    {
        if(value.empty())
        {
            return {};
        }

        int32_t required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int32_t>(value.size()), nullptr, 0, nullptr, nullptr);
        easyvrui::REQUIRE_TRANSPORT(required > 0, easyvrui::language_key_t::service_identity_mismatch);
        string result(static_cast<size_t>(required), char{});
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int32_t>(value.size()), result.data(), required, nullptr, nullptr);
        return result;
    }

    static filesystem::path get_module_path()
    {
        HMODULE module = nullptr;
        easyvrui::REQUIRE_TRANSPORT(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&get_module_path), &module), easyvrui::language_key_t::executable_location_failed);
        vector<wchar_t> value(INITIAL_PATH_CAPACITY);

        for(;;)
        {
            DWORD length = GetModuleFileNameW(module, value.data(), static_cast<DWORD>(value.size()));
            easyvrui::REQUIRE_TRANSPORT(length != 0u, easyvrui::language_key_t::executable_location_failed);

            if(static_cast<size_t>(length) < value.size())
            {
                return wstring(value.data(), static_cast<size_t>(length));
            }

            value.resize(value.size() * PATH_CAPACITY_GROWTH);
        }
    }

    static bool read_exact(HANDLE pipe, uint8_t *data, size_t size, chrono::steady_clock::time_point deadline)
    {
        pipe_handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
        easyvrui::REQUIRE_TRANSPORT(event.get_handle() != nullptr, easyvrui::language_key_t::service_identity_mismatch);

        while(size > 0u)
        {
            auto remaining = chrono::duration_cast<chrono::milliseconds>(deadline - chrono::steady_clock::now());

            if(remaining.count() <= 0)
            {
                return false;
            }

            OVERLAPPED operation{};
            operation.hEvent = event.get_handle();
            ResetEvent(operation.hEvent);
            DWORD request = static_cast<DWORD>(min(size, static_cast<size_t>(numeric_limits<DWORD>::max())));
            DWORD received = 0u;
            BOOL completed = ReadFile(pipe, data, request, &received, &operation);

            if(!completed)
            {
                if(GetLastError() != static_cast<DWORD>(ERROR_IO_PENDING))
                {
                    return false;
                }

                DWORD status = WaitForSingleObject(operation.hEvent, static_cast<DWORD>(remaining.count()));

                if(status != static_cast<DWORD>(WAIT_OBJECT_0))
                {
                    CancelIoEx(pipe, &operation);
                    GetOverlappedResult(pipe, &operation, &received, TRUE);
                    return false;
                }

                if(!GetOverlappedResult(pipe, &operation, &received, FALSE))
                {
                    return false;
                }
            }

            if(received == 0u)
            {
                return false;
            }

            data += received;
            size -= static_cast<size_t>(received);
        }

        return true;
    }

    static optional<service_descriptor_t> get_local_descriptor()
    {
        if(!WaitNamedPipeW(BOOTSTRAP_PIPE_NAME, PIPE_WAIT_MILLISECOND))
        {
            return {};
        }

        pipe_handle pipe(CreateFileW(BOOTSTRAP_PIPE_NAME, GENERIC_READ, 0u, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr));

        if(pipe.get_handle() == INVALID_HANDLE_VALUE)
        {
            return {};
        }

        try
        {
            auto deadline = chrono::steady_clock::now() + PIPE_OPERATION_TIMEOUT;
            array<uint8_t, sizeof(uint64_t)> header{};

            if(!read_exact(pipe.get_handle(), header.data(), header.size(), deadline))
            {
                return {};
            }

            uint64_t length = decode_frame_size(header);

            if((length == 0u) || (length > static_cast<uint64_t>(numeric_limits<size_t>::max())))
            {
                return {};
            }

            vector<uint8_t> payload;
            size_t byte_count = static_cast<size_t>(length);
            easyvrui::REQUIRE_TRANSPORT(byte_count <= payload.max_size(), easyvrui::language_key_t::invalid_frame_length);

            while(payload.size() < byte_count)
            {
                size_t offset = payload.size();
                size_t count = min(byte_count - offset, FRAME_READ_CHUNK_BYTE_COUNT);
                payload.resize(offset + count);

                if(!read_exact(pipe.get_handle(), payload.data() + offset, count, deadline))
                {
                    return {};
                }
            }

            nlohmann::json value = decode_json(string_view(reinterpret_cast<const char *>(payload.data()), payload.size()));

            if((read_json_unsigned(value.at(easyvrui::get_common_key(easyvrui::common_key_t::version))) != static_cast<uint64_t>(PROTOCOL_VERSION)) || !value.at(easyvrui::get_response_key(easyvrui::response_key_t::port)).is_number_unsigned())
            {
                return {};
            }

            service_descriptor_t result;
            result.host = "127.0.0.1";
            result.port = static_cast<uint16_t>(read_json_unsigned(value.at(easyvrui::get_response_key(easyvrui::response_key_t::port)), numeric_limits<uint16_t>::max()));
            easyvrui::REQUIRE_TRANSPORT(result.port != 0u, easyvrui::language_key_t::service_identity_mismatch);
            result.access_credential = value.at(easyvrui::get_response_key(easyvrui::response_key_t::access_credential)).get<string>();
            result.public_key_fingerprint = value.at(easyvrui::get_response_key(easyvrui::response_key_t::public_key_fingerprint)).get<string>();
            result.process_id = static_cast<uint32_t>(read_json_unsigned(value.at(easyvrui::get_common_key(easyvrui::common_key_t::process_id)), numeric_limits<uint32_t>::max()));
            easyvrui::REQUIRE_TRANSPORT(!result.access_credential.empty() && !result.public_key_fingerprint.empty(), easyvrui::language_key_t::service_identity_mismatch);
            result.local = true;
            return result;
        }
        catch(...)
        {
            return {};
        }
    }

    optional<service_descriptor_t> get_remote_descriptor(const vector<wstring> &argument_list)
    {
        static constexpr uint32_t PORT_DIGIT_BASE = 10u;
        unordered_map<wstring_view, wstring> value_map;

        for(size_t index = 0u;index < argument_list.size();index++)
        {
            wstring_view argument = argument_list[index];
            size_t separator = argument.find(L'=');
            wstring_view name = argument.substr(0u, separator);

            if((((name != HOST_ARGUMENT_NAME) && (name != PORT_ARGUMENT_NAME)) && (name != CREDENTIAL_ARGUMENT_NAME)) && (name != FINGERPRINT_ARGUMENT_NAME))
            {
                continue;
            }

            easyvrui::REQUIRE_TRANSPORT(separator != wstring_view::npos, easyvrui::language_key_t::service_identity_mismatch);
            wstring value(argument.substr(separator + size_t{1u}));
            easyvrui::REQUIRE_TRANSPORT(!value.empty(), easyvrui::language_key_t::service_identity_mismatch);
            easyvrui::REQUIRE_TRANSPORT(value_map.emplace(name, move(value)).second, easyvrui::language_key_t::service_identity_mismatch);
        }

        if(value_map.empty())
        {
            return {};
        }

        easyvrui::REQUIRE_TRANSPORT((value_map.contains(HOST_ARGUMENT_NAME) && value_map.contains(CREDENTIAL_ARGUMENT_NAME)) && value_map.contains(FINGERPRINT_ARGUMENT_NAME), easyvrui::language_key_t::service_identity_mismatch);
        uint16_t port = DEFAULT_SERVICE_PORT;

        if(auto configured = value_map.find(PORT_ARGUMENT_NAME); configured != value_map.end())
        {
            uint32_t value = 0u;

            for(wchar_t character : configured->second)
            {
                easyvrui::REQUIRE_TRANSPORT((character >= L'0') && (character <= L'9'), easyvrui::language_key_t::service_identity_mismatch);
                uint32_t digit = static_cast<uint32_t>(character - L'0');
                easyvrui::REQUIRE_TRANSPORT(value <= ((static_cast<uint32_t>(numeric_limits<uint16_t>::max()) - digit) / PORT_DIGIT_BASE), easyvrui::language_key_t::service_identity_mismatch);
                value = (value * PORT_DIGIT_BASE) + digit;
            }

            easyvrui::REQUIRE_TRANSPORT(value != 0u, easyvrui::language_key_t::service_identity_mismatch);
            port = static_cast<uint16_t>(value);
        }

        service_descriptor_t result;
        result.host = convert_to_utf8(value_map.at(HOST_ARGUMENT_NAME));
        result.port = port;
        result.access_credential = convert_to_utf8(value_map.at(CREDENTIAL_ARGUMENT_NAME));
        result.public_key_fingerprint = convert_to_utf8(value_map.at(FINGERPRINT_ARGUMENT_NAME));
        return result;
    }

    uint32_t get_current_process_id()
    {
        return GetCurrentProcessId();
    }

    bool is_remote_service_configured()
    {
        return get_remote_descriptor(easyvrui::get_command_argument_list()).has_value();
    }

    optional<service_descriptor_t> discover_service()
    {
        if(auto descriptor = get_remote_descriptor(easyvrui::get_command_argument_list()); descriptor)
        {
            return descriptor;
        }

        return get_local_descriptor();
    }

    void launch_service()
    {
        filesystem::path executable;
        optional<wstring> configured = get_environment_variable(ENGINE_ENVIRONMENT_NAME);

        if(configured)
        {
            executable = *configured;
        }

        if(executable.empty())
        {
            auto module_directory = get_module_path().parent_path();
            auto installation = easyvrui::get_installation_directory(module_directory);
            executable = installation.empty() ? (module_directory / ENGINE_FILE_NAME) : ((installation / "bin") / ENGINE_FILE_NAME);

            if(!filesystem::is_regular_file(executable))
            {
                executable = (filesystem::current_path() / DEVELOPMENT_ENGINE_DIRECTORY) / ENGINE_FILE_NAME;
            }
        }

        easyvrui::REQUIRE_TRANSPORT(filesystem::is_regular_file(executable), easyvrui::language_key_t::native_service_required);
        executable = filesystem::absolute(executable).lexically_normal();
        wstring command = (L"\"" + executable.wstring()) + L"\"";
        STARTUPINFOW startup{};
        startup.cb = static_cast<DWORD>(sizeof(startup));
        PROCESS_INFORMATION process{};
        easyvrui::REQUIRE_TRANSPORT(CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, executable.parent_path().c_str(), &startup, &process), easyvrui::language_key_t::native_service_start_failed);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}