#include "service_link.h"
#include "authentication.h"
#include "discovery.h"
#include "json_encode.h"
#include "easyvr/serialization/protocol_key.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/localization/error.h"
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
        easyvr::REQUIRE_TRANSPORT(!session_name.empty(), easyvr::language_key_t::operation_failed);
        auto deadline = chrono::steady_clock::now() + SERVICE_START_TIMEOUT;
        bool launched = false;
        uint32_t process_id = get_current_process_id();

        while(chrono::steady_clock::now() < deadline)
        {
            easyvr::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvr::language_key_t::service_connection_cancelled);
            auto descriptor = discover_service();
            easyvr::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvr::language_key_t::service_connection_cancelled);

            if(descriptor)
            {
                try
                {
                    channel candidate = channel::connect(descriptor->host, descriptor->port, descriptor->public_key_fingerprint);
                    easyvr::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvr::language_key_t::service_connection_cancelled);
                    candidate.set_deadline(AUTHENTICATION_TIMEOUT_MILLISECOND);
                    string client_nonce = generate_random_hex(NONCE_BYTE_COUNT);
                    candidate.write(nlohmann::json{{easyvr::get_common_key(easyvr::common_key_t::message_type), easyvr::get_message_type_key(easyvr::message_type_key_t::client_hello)}, {easyvr::get_common_key(easyvr::common_key_t::version), ENDPOINT_PROTOCOL_VERSION}, {easyvr::get_common_key(easyvr::common_key_t::name), easyvr::convert_u32str_to_str(session_name)}, {easyvr::get_common_key(easyvr::common_key_t::process_id), process_id}, {easyvr::get_request_key(easyvr::request_key_t::client_nonce), client_nonce}});
                    auto challenge = candidate.read();
                    easyvr::REQUIRE_TRANSPORT((challenge && (easyvr::parse_message_type_key(challenge->value(easyvr::get_common_key(easyvr::common_key_t::message_type), string{})) == easyvr::message_type_key_t::challenge)) && (read_json_unsigned(challenge->at(easyvr::get_common_key(easyvr::common_key_t::version))) == static_cast<uint64_t>(ENDPOINT_PROTOCOL_VERSION)), easyvr::language_key_t::service_identity_mismatch);
                    string server_nonce = challenge->at(easyvr::get_common_key(easyvr::common_key_t::server_nonce)).get<string>();
                    string proof = calculate_hmac_sha256_hex(descriptor->access_credential, build_authentication_message(client_nonce, server_nonce));
                    candidate.write(nlohmann::json{{easyvr::get_common_key(easyvr::common_key_t::message_type), easyvr::get_message_type_key(easyvr::message_type_key_t::authenticate)}, {easyvr::get_request_key(easyvr::request_key_t::proof), proof}});
                    auto reply = candidate.read();
                    easyvr::REQUIRE_TRANSPORT((reply && (easyvr::parse_message_type_key(reply->value(easyvr::get_common_key(easyvr::common_key_t::message_type), string{})) == easyvr::message_type_key_t::welcome)) && (read_json_unsigned(reply->at(easyvr::get_common_key(easyvr::common_key_t::version))) == static_cast<uint64_t>(ENDPOINT_PROTOCOL_VERSION)), easyvr::language_key_t::service_identity_mismatch);
                    easyvr::REQUIRE_TRANSPORT(!descriptor->local || ((reply->at(easyvr::get_common_key(easyvr::common_key_t::process_id)) == descriptor->process_id) && (reply->at(easyvr::get_common_key(easyvr::common_key_t::owner_process_id)) == process_id)), easyvr::language_key_t::service_identity_mismatch);
                    session_id = read_json_unsigned(reply->at(easyvr::get_common_key(easyvr::common_key_t::session_id)));
                    read_json_unsigned(reply->at(easyvr::get_common_key(easyvr::common_key_t::owner_process_id)), numeric_limits<uint32_t>::max());
                    read_json_unsigned(reply->at(easyvr::get_common_key(easyvr::common_key_t::owner_created)));
                    session_token = reply->at(easyvr::get_common_key(easyvr::common_key_t::session_token)).get<string>();
                    server_process_id = static_cast<uint32_t>(read_json_unsigned(reply->at(easyvr::get_common_key(easyvr::common_key_t::process_id)), numeric_limits<uint32_t>::max()));
                    easyvr::REQUIRE_TRANSPORT((session_id != 0u) && !session_token.empty(), easyvr::language_key_t::service_identity_mismatch);
                    easyvr::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvr::language_key_t::service_connection_cancelled);
                    candidate.set_deadline(0u);
                    candidate.set_timeout(0u);
                    socket = move(candidate);
                    return;
                }
                catch(const exception &)
                {
                    easyvr::REQUIRE_TRANSPORT(!cancelled || !cancelled(), easyvr::language_key_t::service_connection_cancelled);

                    if(!descriptor->local)
                    {
                        throw;
                    }
                }
            }

            if(!launched)
            {
                easyvr::REQUIRE_TRANSPORT(!is_remote_service_configured(), easyvr::language_key_t::remote_service_unavailable);
                launch_service();
                launched = true;
            }

            this_thread::sleep_for(SERVICE_RETRY_DELAY);
        }

        throw easyvr::localized_runtime_error(easyvr::language_key_t::service_startup_timeout);
    }
}