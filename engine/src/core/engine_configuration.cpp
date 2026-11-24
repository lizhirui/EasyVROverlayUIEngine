#include "engine_configuration.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "driver/ipc/ipc_security.h"
#include "serialization/json_encode.h"
#include <json.hpp>
#include <exception>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <utility>
#include <vector>
#include <system_error>

using namespace std;

engine_configuration::engine_configuration(const filesystem::path &path, bool persist_default)
{
    string path_text = convert_u32str_to_str(path.u32string());
    nlohmann::json configuration = nlohmann::json::object();
    error_code filesystem_error;
    bool exists = filesystem::exists(path, filesystem_error);
    REQUIRE(!filesystem_error, error_key_t::configuration_read_failed, path_text);

    if(exists)
    {
        ifstream input(path, ios::binary);
        REQUIRE(input.is_open(), error_key_t::configuration_read_failed, path_text);

        try
        {
            configuration = nlohmann::json::parse(input);
        }
        catch(const nlohmann::json::exception &)
        {
            fail(error_key_t::configuration_invalid, path_text);
        }

        REQUIRE(configuration.is_object(), error_key_t::configuration_invalid, path_text);
    }

    bool changed = !exists;

    if(!configuration.contains(get_common_key(common_key_t::ipc_service_port)))
    {
        configuration[get_common_key(common_key_t::ipc_service_port)] = DEFAULT_IPC_SERVICE_PORT;
        changed = true;
    }

    const auto &port_value = configuration.at(get_common_key(common_key_t::ipc_service_port));
    REQUIRE(port_value.is_number_unsigned(), error_key_t::ipc_service_port_invalid);
    uint64_t port = port_value.get<uint64_t>();
    REQUIRE((port >= MINIMUM_IPC_SERVICE_PORT) && (port <= static_cast<uint64_t>(numeric_limits<uint16_t>::max())), error_key_t::ipc_service_port_invalid);
    ipc_service_port = static_cast<uint16_t>(port);

    if(!configuration.contains(get_response_key(response_key_t::access_credential)))
    {
        configuration[get_response_key(response_key_t::access_credential)] = generate_random_hex(ACCESS_CREDENTIAL_BYTE_COUNT);
        changed = true;
    }

    const auto &credential_value = configuration.at(get_response_key(response_key_t::access_credential));
    REQUIRE(credential_value.is_string(), error_key_t::access_credential_invalid);
    access_credential = credential_value.get<string>();
    REQUIRE(!access_credential.empty(), error_key_t::access_credential_invalid);

    if(!configuration.contains(get_common_key(common_key_t::provider_list)))
    {
        configuration[get_common_key(common_key_t::provider_list)] = nlohmann::json::array({{{get_common_key(common_key_t::name), DEFAULT_LAYOUT_NAME}, {get_request_key(request_key_t::role), get_provider_role_key(provider_role_key_t::layout)}, {get_common_key(common_key_t::executable), DEFAULT_LAYOUT_EXECUTABLE}, {get_common_key(common_key_t::argument_list), nlohmann::json::array()}}, {{get_common_key(common_key_t::name), DEFAULT_IME_NAME}, {get_request_key(request_key_t::role), get_provider_role_key(provider_role_key_t::ime)}, {get_common_key(common_key_t::language), DEFAULT_IME_LANGUAGE}, {get_common_key(common_key_t::executable), DEFAULT_IME_EXECUTABLE}, {get_common_key(common_key_t::argument_list), nlohmann::json::array()}}});
        configuration[get_common_key(common_key_t::provider_list)].push_back({{get_common_key(common_key_t::name), DEFAULT_CHINESE_IME_NAME}, {get_request_key(request_key_t::role), get_provider_role_key(provider_role_key_t::ime)}, {get_common_key(common_key_t::language), DEFAULT_CHINESE_IME_LANGUAGE}, {get_common_key(common_key_t::executable), DEFAULT_CHINESE_IME_EXECUTABLE}, {get_common_key(common_key_t::argument_list), nlohmann::json::array()}});
        configuration[get_common_key(common_key_t::provider_list)].push_back({{get_common_key(common_key_t::name), DEFAULT_JAPANESE_IME_NAME}, {get_request_key(request_key_t::role), get_provider_role_key(provider_role_key_t::ime)}, {get_common_key(common_key_t::language), DEFAULT_JAPANESE_IME_LANGUAGE}, {get_common_key(common_key_t::executable), DEFAULT_JAPANESE_IME_EXECUTABLE}, {get_common_key(common_key_t::argument_list), nlohmann::json::array()}});
        changed = true;
    }

    const auto &description_list = configuration.at(get_common_key(common_key_t::provider_list));
    REQUIRE(description_list.is_array(), error_key_t::input_provider_configuration_invalid, path_text);

    for(const auto &description : description_list)
    {
        REQUIRE(description.is_object(), error_key_t::input_provider_configuration_invalid, path_text);
        auto name = description.find(get_common_key(common_key_t::name));
        auto role = description.find(get_request_key(request_key_t::role));
        auto executable = description.find(get_common_key(common_key_t::executable));
        REQUIRE((((((name != description.end()) && name->is_string()) && (role != description.end())) && role->is_string()) && (executable != description.end())) && executable->is_string(), error_key_t::input_provider_configuration_invalid, path_text);
        auto selected_role = parse_provider_role_key(role->get_ref<const string &>());
        REQUIRE(selected_role.has_value(), error_key_t::invalid_input_provider_role);
        input_provider_configuration_t definition;
        definition.name = convert_str_to_u32str(name->get<string>());
        definition.role = *selected_role;
        auto administrator = description.value("run_as_administrator", nlohmann::json(false));
        REQUIRE(administrator.is_boolean(), error_key_t::input_provider_configuration_invalid, path_text);
        definition.run_as_administrator = administrator.get<bool>();

        if(definition.role == provider_role_key_t::ime)
        {
            auto language = description.find(get_common_key(common_key_t::language));
            REQUIRE((language == description.end()) || language->is_string(), error_key_t::input_provider_configuration_invalid, path_text);
            definition.language = (language == description.end()) ? DEFAULT_IME_LANGUAGE : language->get<string>();
            REQUIRE(!definition.language.empty(), error_key_t::input_provider_configuration_invalid, path_text);
            convert_str_to_u32str(definition.language);
        }

        definition.executable = filesystem::path(convert_str_to_u32str(executable->get<string>()));
        REQUIRE(!definition.name.empty() && !definition.executable.empty(), error_key_t::input_provider_configuration_invalid, path_text);

        if(definition.executable.is_relative())
        {
            definition.executable = filesystem::absolute(path.parent_path() / definition.executable);
        }

        auto argument_list = description.value(get_common_key(common_key_t::argument_list), nlohmann::json::array());
        REQUIRE(argument_list.is_array(), error_key_t::input_provider_configuration_invalid, path_text);

        for(const auto &argument : argument_list)
        {
            REQUIRE(argument.is_string(), error_key_t::input_provider_configuration_invalid, path_text);
            definition.argument_list.push_back(convert_str_to_u32str(argument.get<string>()));
        }

        provider_list.push_back(move(definition));
    }

    if(!configuration.contains(get_common_key(common_key_t::desktop)))
    {
        configuration[get_common_key(common_key_t::desktop)] = nlohmann::json{{get_common_key(common_key_t::executable), DEFAULT_DESKTOP_EXECUTABLE}, {get_common_key(common_key_t::argument_list), nlohmann::json::array()}, {"run_as_administrator", true}};
        changed = true;
    }

    const auto &desktop = configuration.at(get_common_key(common_key_t::desktop));
    REQUIRE(desktop.is_object(), error_key_t::configuration_invalid, path_text);
    auto administrator = desktop.value("run_as_administrator", nlohmann::json(false));
    REQUIRE(administrator.is_boolean(), error_key_t::configuration_invalid, path_text);
    desktop_run_as_administrator = administrator.get<bool>();
    auto desktop_path = desktop.find(get_common_key(common_key_t::executable));
    REQUIRE((desktop_path != desktop.end()) && desktop_path->is_string(), error_key_t::configuration_invalid, path_text);
    desktop_executable = filesystem::path(convert_str_to_u32str(desktop_path->get<string>()));
    REQUIRE(!desktop_executable.empty(), error_key_t::configuration_invalid, path_text);

    if(desktop_executable.is_relative())
    {
        desktop_executable = filesystem::absolute(path.parent_path() / desktop_executable);
    }

    auto desktop_argument = desktop.value(get_common_key(common_key_t::argument_list), nlohmann::json::array());
    REQUIRE(desktop_argument.is_array(), error_key_t::configuration_invalid, path_text);

    for(const auto &argument : desktop_argument)
    {
        REQUIRE(argument.is_string(), error_key_t::configuration_invalid, path_text);
        desktop_argument_list.push_back(convert_str_to_u32str(argument.get<string>()));
    }

    if(changed && persist_default)
    {
        ofstream output(path, ios::binary | ios::trunc);
        REQUIRE(output.is_open(), error_key_t::configuration_write_failed, path_text);
        output << encode_json(configuration);
        output.flush();
        REQUIRE(output.good(), error_key_t::configuration_write_failed, path_text);
    }
}

uint16_t engine_configuration::get_ipc_service_port() const
{
    return ipc_service_port;
}

const string &engine_configuration::get_access_credential() const
{
    return access_credential;
}

const vector<input_provider_configuration_t> &engine_configuration::get_input_provider_list() const
{
    return provider_list;
}

const filesystem::path &engine_configuration::get_desktop_executable() const
{
    return desktop_executable;
}

const vector<u32string> &engine_configuration::get_desktop_argument_list() const
{
    return desktop_argument_list;
}

bool engine_configuration::get_desktop_run_as_administrator() const
{
    return desktop_run_as_administrator;
}