#include "service_link.h"
#include "easyvrui/localization/require.h"
#include "authentication.h"
#include "discovery.h"
#include "json_encode.h"
#include "easyvrui/serialization/protocol_key.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/localization/error.h"
#include <json.hpp>
#include <limits>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <string>
#include <thread>
#include <utility>

namespace wire
{
    using namespace std;

    string service_link::build_authentication_message(const string &client_nonce, const string &server_nonce)
    {
        string result = AUTHENTICATION_CONTEXT;
        result += '\n';
        result += client_nonce;
        result += '\n';
        result += server_nonce;
        return result;
    }

    service_link::service_link(const u32string &session_name, function<bool()> cancelled)
    {
        easyvrui::REQUIRE_TRANSPORT(!session_name.empty(), easyvrui::language_key_t::operation_failed);
        auto deadline = chrono::steady_clock::now() + SERVICE_START_TIMEOUT;
        bool launched = false;
        uint32_t process_id = get_current_process_id();

        while(chrono::steady_clock::now() < deadline)
        {
            easyvrui::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvrui::language_key_t::service_connection_cancelled);
            auto descriptor = discover_service();
            easyvrui::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvrui::language_key_t::service_connection_cancelled);

            if(descriptor)
            {
                try
                {
                    channel candidate = channel::connect(descriptor->host, descriptor->port, descriptor->public_key_fingerprint);
                    easyvrui::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvrui::language_key_t::service_connection_cancelled);
                    candidate.set_deadline(AUTHENTICATION_TIMEOUT_MILLISECOND);
                    string client_nonce = generate_random_hex(NONCE_BYTE_COUNT);
                    candidate.write(nlohmann::json{{easyvrui::get_common_key(easyvrui::common_key_t::message_type), easyvrui::get_message_type_key(easyvrui::message_type_key_t::client_hello)}, {easyvrui::get_common_key(easyvrui::common_key_t::version), ENDPOINT_PROTOCOL_VERSION}, {easyvrui::get_common_key(easyvrui::common_key_t::name), easyvrui::convert_u32str_to_str(session_name)}, {easyvrui::get_common_key(easyvrui::common_key_t::process_id), process_id}, {easyvrui::get_request_key(easyvrui::request_key_t::client_nonce), client_nonce}});
                    auto challenge = candidate.read();
                    easyvrui::REQUIRE_TRANSPORT((challenge && (easyvrui::parse_message_type_key(challenge->value(easyvrui::get_common_key(easyvrui::common_key_t::message_type), string{})) == easyvrui::message_type_key_t::challenge)) && (read_json_unsigned(challenge->at(easyvrui::get_common_key(easyvrui::common_key_t::version))) == static_cast<uint64_t>(ENDPOINT_PROTOCOL_VERSION)), easyvrui::language_key_t::service_identity_mismatch);
                    string server_nonce = challenge->at(easyvrui::get_common_key(easyvrui::common_key_t::server_nonce)).get<string>();
                    string proof = calculate_hmac_sha256_hex(descriptor->access_credential, build_authentication_message(client_nonce, server_nonce));
                    candidate.write(nlohmann::json{{easyvrui::get_common_key(easyvrui::common_key_t::message_type), easyvrui::get_message_type_key(easyvrui::message_type_key_t::authenticate)}, {easyvrui::get_request_key(easyvrui::request_key_t::proof), proof}});
                    auto reply = candidate.read();
                    easyvrui::REQUIRE_TRANSPORT((reply && (easyvrui::parse_message_type_key(reply->value(easyvrui::get_common_key(easyvrui::common_key_t::message_type), string{})) == easyvrui::message_type_key_t::welcome)) && (read_json_unsigned(reply->at(easyvrui::get_common_key(easyvrui::common_key_t::version))) == static_cast<uint64_t>(ENDPOINT_PROTOCOL_VERSION)), easyvrui::language_key_t::service_identity_mismatch);
                    easyvrui::REQUIRE_TRANSPORT(!descriptor->local || ((reply->at(easyvrui::get_common_key(easyvrui::common_key_t::process_id)) == descriptor->process_id) && (reply->at(easyvrui::get_common_key(easyvrui::common_key_t::owner_process_id)) == process_id)), easyvrui::language_key_t::service_identity_mismatch);
                    session_id = read_json_unsigned(reply->at(easyvrui::get_common_key(easyvrui::common_key_t::session_id)));
                    read_json_unsigned(reply->at(easyvrui::get_common_key(easyvrui::common_key_t::owner_process_id)), numeric_limits<uint32_t>::max());
                    read_json_unsigned(reply->at(easyvrui::get_common_key(easyvrui::common_key_t::owner_created)));
                    session_token = reply->at(easyvrui::get_common_key(easyvrui::common_key_t::session_token)).get<string>();
                    server_process_id = static_cast<uint32_t>(read_json_unsigned(reply->at(easyvrui::get_common_key(easyvrui::common_key_t::process_id)), numeric_limits<uint32_t>::max()));
                    easyvrui::REQUIRE_TRANSPORT((session_id != 0u) && !session_token.empty(), easyvrui::language_key_t::service_identity_mismatch);
                    easyvrui::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvrui::language_key_t::service_connection_cancelled);
                    candidate.set_deadline(0u);
                    candidate.set_timeout(0u);
                    socket = move(candidate);
                    return;
                }
                catch(const exception &)
                {
                    easyvrui::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvrui::language_key_t::service_connection_cancelled);

                    if(!descriptor->local)
                    {
                        throw;
                    }
                }
            }

            if(!launched)
            {
                easyvrui::REQUIRE_TRANSPORT(!is_remote_service_configured(), easyvrui::language_key_t::remote_service_unavailable);
                launch_service();
                launched = true;
            }

            this_thread::sleep_for(SERVICE_RETRY_DELAY);
        }

        throw easyvrui::localized_runtime_error(easyvrui::language_key_t::service_startup_timeout);
    }
}