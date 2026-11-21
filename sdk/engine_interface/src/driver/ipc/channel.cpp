#include "channel.h"
#include "easyvrui/localization/require.h"
#include "json_encode.h"
#include "wire.h"
#include "easyvrui/localization/error.h"
#include "easyvrui/common/text_encoding.h"
#include <json.hpp>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>
#include <bcrypt.h>
#include <winternl.h>
#include <schannel.h>
#include <security.h>
#include <wincrypt.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace wire
{
    class channel::implementation
    {
        private:
            static constexpr uint32_t DEFAULT_SOCKET_TIMEOUT_MILLISECOND = 5000u;
            static constexpr uint32_t CONNECTION_TIMEOUT_MILLISECOND = 2000u;
            static constexpr chrono::seconds FRAME_WRITE_TIMEOUT{10};
            static constexpr uint32_t MILLISECOND_COUNT_PER_SECOND = 1000u;
            static constexpr uint32_t MICROSECOND_COUNT_PER_MILLISECOND = 1000u;
            static constexpr size_t TLS_RECEIVE_BLOCK_SIZE = 16384u;
            static constexpr size_t FRAME_READ_CHUNK_BYTE_COUNT = 16384u;
            static constexpr size_t RECORD_BUFFER_COUNT = 4u;
            static constexpr size_t HANDSHAKE_BUFFER_COUNT = 2u;
            static constexpr uint32_t HANDSHAKE_WRITE_POLL_MILLISECOND = 10u;
            SOCKET socket = INVALID_SOCKET;
            CredHandle credential_handle{};
            CtxtHandle context{};
            SecPkgContext_StreamSizes stream_size_record{};
            vector<uint8_t> encrypted;
            vector<uint8_t> plaintext;
            size_t plaintext_offset = 0u;
            bool credential_ready = false;
            bool context_ready = false;
            atomic<bool> closed = false;
            atomic<bool> stopped = false;
            mutex write_mutex;
            mutex context_mutex;
            condition_variable handshake_ready;
            bool negotiating = false;
            mutex frame_mutex;
            vector<uint8_t> outgoing_frame;
            vector<uint8_t> outgoing_record;
            optional<chrono::steady_clock::time_point> operation_deadline;
            optional<chrono::steady_clock::time_point> frame_write_deadline;
            uint32_t socket_timeout_millisecond = DEFAULT_SOCKET_TIMEOUT_MILLISECOND;
            string server_host;
            string pinned_public_key;
            friend class channel;

            static bool connect_with_timeout(SOCKET socket, const addrinfo &address, int32_t &error)
            {
                u_long nonblocking = 1ul;

                if(ioctlsocket(socket, FIONBIO, &nonblocking) != 0)
                {
                    error = WSAGetLastError();
                    return false;
                }

                int32_t result = ::connect(socket, address.ai_addr, static_cast<int32_t>(address.ai_addrlen));
                error = (result == 0) ? 0 : WSAGetLastError();

                if(error == static_cast<int32_t>(WSAEWOULDBLOCK))
                {
                    fd_set writable;
                    fd_set failed;
                    FD_ZERO(&writable);
                    FD_ZERO(&failed);
                    FD_SET(socket, &writable);
                    FD_SET(socket, &failed);
                    timeval duration{};
                    duration.tv_sec = static_cast<int32_t>(CONNECTION_TIMEOUT_MILLISECOND / MILLISECOND_COUNT_PER_SECOND);
                    duration.tv_usec = static_cast<int32_t>((CONNECTION_TIMEOUT_MILLISECOND % MILLISECOND_COUNT_PER_SECOND) * MICROSECOND_COUNT_PER_MILLISECOND);
                    result = select(0, nullptr, &writable, &failed, &duration);

                    if(result > 0)
                    {
                        int32_t error_size = static_cast<int32_t>(sizeof(error));

                        if(getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &error_size) != 0)
                        {
                            error = WSAGetLastError();
                        }
                    }
                    else
                    {
                        error = (result == 0) ? static_cast<int32_t>(WSAETIMEDOUT) : WSAGetLastError();
                    }
                }

                nonblocking = 0ul;

                if(ioctlsocket(socket, FIONBIO, &nonblocking) != 0)
                {
                    error = WSAGetLastError();
                }

                return error == 0;
            }

            static void require_tls(SECURITY_STATUS status, source_location location = source_location::current())
            {
                if(status != SEC_E_OK)
                {
                    throw easyvrui::localized_runtime_error(easyvrui::language_key_t::tls_operation_failed, vector<string>{to_string(status), location.function_name(), to_string(location.line())}, location, "status == SEC_E_OK");
                }
            }

            static wstring convert_to_utf16(const string &value)
            {
                if(value.empty())
                {
                    return {};
                }

                int32_t required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int32_t>(value.size()), nullptr, 0);
                easyvrui::REQUIRE_TRANSPORT(required > 0, easyvrui::language_key_t::service_connection_failed);
                wstring result(static_cast<size_t>(required), wchar_t{});
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int32_t>(value.size()), result.data(), required);
                return result;
            }

            static string normalize_fingerprint(string value)
            {
                erase_if(value, [](uint8_t character)
                {
                    return isspace(character) || (character == static_cast<uint8_t>(':'));
                });

                ranges::transform(value, value.begin(), [](uint8_t character)
                {
                    return static_cast<char>(tolower(character));
                });

                return value;
            }

            static string calculate_public_key_fingerprint(PCCERT_CONTEXT certificate)
            {
                DWORD public_key_size = 0u;
                easyvrui::REQUIRE_TRANSPORT(CryptEncodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, &certificate->pCertInfo->SubjectPublicKeyInfo, 0u, nullptr, nullptr, &public_key_size), easyvrui::language_key_t::tls_operation_failed);
                vector<uint8_t> public_key(static_cast<size_t>(public_key_size));
                easyvrui::REQUIRE_TRANSPORT(CryptEncodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, &certificate->pCertInfo->SubjectPublicKeyInfo, 0u, nullptr, public_key.data(), &public_key_size), easyvrui::language_key_t::tls_operation_failed);
                DWORD hash_size = 0u;
                easyvrui::REQUIRE_TRANSPORT(CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0u, nullptr, public_key.data(), public_key_size, nullptr, &hash_size), easyvrui::language_key_t::tls_operation_failed);
                vector<uint8_t> hash(static_cast<size_t>(hash_size));
                easyvrui::REQUIRE_TRANSPORT(CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0u, nullptr, public_key.data(), public_key_size, hash.data(), &hash_size), easyvrui::language_key_t::tls_operation_failed);
                return easyvrui::convert_byte_buffer_to_hex(hash.data(), static_cast<size_t>(hash_size));
            }

            void update_operation_timeout(int32_t option)
            {
                auto deadline = operation_deadline;

                if((option == SO_SNDTIMEO) && frame_write_deadline)
                {
                    if(!deadline || (*frame_write_deadline < *deadline))
                    {
                        deadline = frame_write_deadline;
                    }
                }

                if(!deadline)
                {
                    return;
                }

                auto remaining = chrono::duration_cast<chrono::milliseconds>((*deadline) - chrono::steady_clock::now());
                easyvrui::REQUIRE_TRANSPORT(remaining.count() > 0, easyvrui::language_key_t::tls_operation_failed);
                DWORD duration = static_cast<DWORD>(remaining.count());
                easyvrui::REQUIRE_TRANSPORT(setsockopt(socket, SOL_SOCKET, option, reinterpret_cast<const char *>(&duration), static_cast<int32_t>(sizeof(duration))) == 0, easyvrui::language_key_t::tls_operation_failed);
            }

            bool receive_encrypted()
            {
                array<uint8_t, TLS_RECEIVE_BLOCK_SIZE> block{};
                update_operation_timeout(SO_RCVTIMEO);
                int32_t count = recv(socket, reinterpret_cast<char *>(block.data()), static_cast<int32_t>(block.size()), 0);

                if(count <= 0)
                {
                    return false;
                }

                encrypted.insert(encrypted.end(), block.begin(), block.begin() + count);
                return true;
            }

            bool wait_socket_readable(uint32_t timeout_millisecond) const
            {
                fd_set readable;
                FD_ZERO(&readable);
                FD_SET(socket, &readable);
                timeval duration{};
                duration.tv_sec = static_cast<int32_t>(timeout_millisecond / MILLISECOND_COUNT_PER_SECOND);
                duration.tv_usec = static_cast<int32_t>((timeout_millisecond % MILLISECOND_COUNT_PER_SECOND) * MICROSECOND_COUNT_PER_MILLISECOND);
                int32_t result = select(0, &readable, nullptr, nullptr, &duration);
                easyvrui::REQUIRE_TRANSPORT(result != SOCKET_ERROR, easyvrui::language_key_t::socket_wait_failed);
                return result > 0;
            }

            unique_lock<mutex> acquire_handshake_write(chrono::steady_clock::time_point deadline)
            {
                unique_lock lock(write_mutex, defer_lock);

                while(!lock.try_lock())
                {
                    easyvrui::REQUIRE_TRANSPORT(!stopped.load(), easyvrui::language_key_t::service_disconnected);
                    auto remaining = chrono::duration_cast<chrono::milliseconds>(deadline - chrono::steady_clock::now());
                    easyvrui::REQUIRE_TRANSPORT(remaining.count() > 0, easyvrui::language_key_t::tls_operation_failed);
                    uint32_t duration = min(static_cast<uint32_t>(remaining.count()), HANDSHAKE_WRITE_POLL_MILLISECOND);

                    if(wait_socket_readable(duration))
                    {
                        easyvrui::REQUIRE_TRANSPORT(receive_encrypted(), easyvrui::language_key_t::tls_operation_failed);
                    }
                }

                return lock;
            }

            bool send_encrypted(const void *data, size_t size)
            {
                const uint8_t *current = static_cast<const uint8_t *>(data);

                while(size > 0u)
                {
                    size_t request = min(size, static_cast<size_t>(numeric_limits<int32_t>::max()));
                    update_operation_timeout(SO_SNDTIMEO);
                    int32_t sent = send(socket, reinterpret_cast<const char *>(current), static_cast<int32_t>(request), 0);

                    if(sent <= 0)
                    {
                        return false;
                    }

                    current += sent;
                    size -= static_cast<size_t>(sent);
                }

                return true;
            }

            void preserve_extra(const SecBuffer *buffer_list, size_t count)
            {
                size_t extra = 0u;

                for(size_t index = 0u;index < count;index++)
                {
                    if(buffer_list[index].BufferType == static_cast<ULONG>(SECBUFFER_EXTRA))
                    {
                        extra = static_cast<size_t>(buffer_list[index].cbBuffer);
                        break;
                    }
                }

                if(extra == 0u)
                {
                    encrypted.clear();
                    return;
                }

                easyvrui::REQUIRE_TRANSPORT(extra <= encrypted.size(), easyvrui::language_key_t::tls_operation_failed);
                vector<uint8_t> remaining(encrypted.end() - static_cast<ptrdiff_t>(extra), encrypted.end());
                encrypted = move(remaining);
            }

            void verify_public_key(const string &expected)
            {
                PCCERT_CONTEXT certificate = nullptr;
                require_tls(QueryContextAttributesW(&context, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &certificate));
                unique_ptr<const CERT_CONTEXT, decltype(&CertFreeCertificateContext)> certificate_memory(certificate, &CertFreeCertificateContext);
                string actual = calculate_public_key_fingerprint(certificate);
                easyvrui::REQUIRE_TRANSPORT(normalize_fingerprint(actual) == normalize_fingerprint(expected), easyvrui::language_key_t::service_identity_mismatch);
            }

            void handshake(const string &host, const string &expected_public_key_fingerprint)
            {
                TimeStamp expiry{};

                if(!credential_ready)
                {
                    TLS_PARAMETERS tls_parameter{};
                    tls_parameter.grbitDisabledProtocols = (((SP_PROT_SSL2) | (SP_PROT_SSL3)) | (SP_PROT_TLS1_0)) | (SP_PROT_TLS1_1);
                    SCH_CREDENTIALS credential_option{};
                    credential_option.dwVersion = SCH_CREDENTIALS_VERSION;
                    credential_option.dwFlags = (SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS) | SCH_USE_STRONG_CRYPTO;
                    credential_option.cTlsParameters = 1u;
                    credential_option.pTlsParameters = &tls_parameter;
                    require_tls(AcquireCredentialsHandleW(nullptr, const_cast<wchar_t *>(UNISP_NAME_W), SECPKG_CRED_OUTBOUND, nullptr, &credential_option, nullptr, nullptr, &credential_handle, &expiry));
                    credential_ready = true;
                }

                static constexpr ULONG REQUEST_FLAG_MASK = (((((ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_CONFIDENTIALITY) | ISC_REQ_EXTENDED_ERROR) | ISC_REQ_MANUAL_CRED_VALIDATION) | ISC_REQ_REPLAY_DETECT) | ISC_REQ_SEQUENCE_DETECT) | ISC_REQ_STREAM;
                ULONG attribute_flag_mask = 0u;
                wstring target = convert_to_utf16(host);

                for(;;)
                {
                    SecBuffer input_buffer_list[HANDSHAKE_BUFFER_COUNT]{};
                    SecBufferDesc input{SECBUFFER_VERSION, static_cast<ULONG>(HANDSHAKE_BUFFER_COUNT), input_buffer_list};
                    SecBufferDesc *input_pointer = nullptr;

                    if(context_ready || !encrypted.empty())
                    {
                        input_buffer_list[0].BufferType = SECBUFFER_TOKEN;
                        input_buffer_list[0].pvBuffer = encrypted.data();
                        input_buffer_list[0].cbBuffer = static_cast<ULONG>(encrypted.size());
                        input_buffer_list[1].BufferType = SECBUFFER_EMPTY;
                        input_pointer = &input;
                    }

                    SecBuffer output_buffer{};
                    output_buffer.BufferType = SECBUFFER_TOKEN;
                    SecBufferDesc output{SECBUFFER_VERSION, 1u, &output_buffer};
                    SECURITY_STATUS status = InitializeSecurityContextW(&credential_handle, context_ready ? &context : nullptr, context_ready ? nullptr : target.data(), REQUEST_FLAG_MASK, 0u, SECURITY_NATIVE_DREP, input_pointer, 0u, &context, &output, &attribute_flag_mask, &expiry);
                    unique_ptr<void, decltype(&FreeContextBuffer)> output_memory(output_buffer.pvBuffer, &FreeContextBuffer);

                    if((status == SEC_I_COMPLETE_NEEDED) || (status == SEC_I_COMPLETE_AND_CONTINUE))
                    {
                        require_tls(CompleteAuthToken(&context, &output));
                    }

                    if(output_buffer.cbBuffer > ULONG{0u})
                    {
                        bool sent = send_encrypted(output_buffer.pvBuffer, static_cast<size_t>(output_buffer.cbBuffer));
                        easyvrui::REQUIRE_TRANSPORT(sent, easyvrui::language_key_t::tls_operation_failed);
                    }

                    if(status == SEC_E_INCOMPLETE_MESSAGE)
                    {
                        easyvrui::REQUIRE_TRANSPORT(receive_encrypted(), easyvrui::language_key_t::tls_operation_failed);
                        continue;
                    }

                    bool complete = (status == SEC_E_OK) || (status == SEC_I_COMPLETE_NEEDED);
                    bool continuing = (status == SEC_I_CONTINUE_NEEDED) || (status == SEC_I_COMPLETE_AND_CONTINUE);

                    if(!complete && !continuing)
                    {
                        require_tls(status);
                    }

                    context_ready = true;
                    preserve_extra(input_buffer_list, HANDSHAKE_BUFFER_COUNT);

                    if(complete)
                    {
                        break;
                    }

                    easyvrui::REQUIRE_TRANSPORT(!encrypted.empty() || receive_encrypted(), easyvrui::language_key_t::tls_operation_failed);
                }

                require_tls(QueryContextAttributesW(&context, SECPKG_ATTR_STREAM_SIZES, &stream_size_record));
                verify_public_key(expected_public_key_fingerprint);
            }

            void resume_handshake(chrono::steady_clock::time_point deadline)
            {
                const auto PREVIOUS_DEADLINE = operation_deadline;

                if(!operation_deadline || (deadline < *operation_deadline))
                {
                    operation_deadline = deadline;
                }

                try
                {
                    handshake(server_host, pinned_public_key);
                    operation_deadline = PREVIOUS_DEADLINE;
                    set_timeout(socket_timeout_millisecond);
                }
                catch(...)
                {
                    operation_deadline = PREVIOUS_DEADLINE;
                    shutdown();
                    throw;
                }
            }

            bool decrypt_next()
            {
                for(;;)
                {
                    if(encrypted.empty() && !receive_encrypted())
                    {
                        return false;
                    }

                    unique_lock lock(context_mutex);
                    SecBuffer buffer_list[RECORD_BUFFER_COUNT]{};
                    buffer_list[0].BufferType = SECBUFFER_DATA;
                    buffer_list[0].pvBuffer = encrypted.data();
                    buffer_list[0].cbBuffer = static_cast<ULONG>(encrypted.size());
                    buffer_list[1].BufferType = SECBUFFER_EMPTY;
                    buffer_list[2].BufferType = SECBUFFER_EMPTY;
                    buffer_list[3].BufferType = SECBUFFER_EMPTY;
                    SecBufferDesc message{SECBUFFER_VERSION, static_cast<ULONG>(RECORD_BUFFER_COUNT), buffer_list};
                    SECURITY_STATUS status = DecryptMessage(&context, &message, 0u, nullptr);

                    if(status == SEC_E_INCOMPLETE_MESSAGE)
                    {
                        lock.unlock();

                        if(!receive_encrypted())
                        {
                            return false;
                        }

                        continue;
                    }

                    if(status == SEC_I_CONTEXT_EXPIRED)
                    {
                        return false;
                    }

                    if(status != SEC_I_RENEGOTIATE)
                    {
                        require_tls(status);
                    }

                    plaintext.clear();
                    plaintext_offset = 0u;

                    for(const SecBuffer &buffer : buffer_list)
                    {
                        if((buffer.BufferType == static_cast<ULONG>(SECBUFFER_DATA)) && (buffer.cbBuffer > ULONG{0u}))
                        {
                            auto begin = static_cast<const uint8_t *>(buffer.pvBuffer);
                            plaintext.assign(begin, begin + buffer.cbBuffer);
                            break;
                        }
                    }

                    preserve_extra(buffer_list, RECORD_BUFFER_COUNT);

                    if(status == SEC_I_RENEGOTIATE)
                    {
                        const auto DEADLINE = chrono::steady_clock::now() + chrono::milliseconds(DEFAULT_SOCKET_TIMEOUT_MILLISECOND);
                        negotiating = true;
                        lock.unlock();

                        try
                        {
                            auto write_lock = acquire_handshake_write(DEADLINE);
                            lock_guard context_lock(context_mutex);
                            resume_handshake(DEADLINE);
                            negotiating = false;
                        }
                        catch(...)
                        {
                            {
                                lock_guard context_lock(context_mutex);
                                negotiating = false;
                            }

                            handshake_ready.notify_all();
                            shutdown();
                            throw;
                        }

                        handshake_ready.notify_all();
                    }

                    if(!plaintext.empty())
                    {
                        return true;
                    }
                }
            }

        public:
            explicit implementation(SOCKET socket) : socket(socket)
            {
                SecInvalidateHandle(&context);
            }

            void start_tls(const string &host, const string &public_key_fingerprint)
            {
                lock_guard lock(write_mutex);
                server_host = host;
                pinned_public_key = public_key_fingerprint;
                operation_deadline = chrono::steady_clock::now() + chrono::milliseconds(DEFAULT_SOCKET_TIMEOUT_MILLISECOND);
                handshake(server_host, pinned_public_key);
                operation_deadline.reset();
            }

            bool read_exact(uint8_t *data, size_t size)
            {
                while(size > 0u)
                {
                    if(plaintext_offset == plaintext.size())
                    {
                        if(!decrypt_next())
                        {
                            return false;
                        }
                    }

                    size_t available = plaintext.size() - plaintext_offset;
                    size_t count = min(size, available);
                    memcpy(data, plaintext.data() + plaintext_offset, count);
                    data += count;
                    size -= count;
                    plaintext_offset += count;
                }

                return true;
            }

            bool write_exact(const uint8_t *data, size_t size)
            {
                const auto DEADLINE = chrono::steady_clock::now() + FRAME_WRITE_TIMEOUT;

                while(size > 0u)
                {
                    unique_lock context_lock(context_mutex);

                    easyvrui::REQUIRE_TRANSPORT(handshake_ready.wait_until(context_lock, DEADLINE, [this]()
                    {
                        return !negotiating || stopped.load();
                    }),
                    easyvrui::language_key_t::tls_operation_failed);
                    easyvrui::REQUIRE_TRANSPORT(!stopped.load(), easyvrui::language_key_t::service_disconnected);
                    context_lock.unlock();
                    unique_lock lock(write_mutex);
                    context_lock.lock();

                    if(negotiating)
                    {
                        continue;
                    }

                    easyvrui::REQUIRE_TRANSPORT(!stopped.load(), easyvrui::language_key_t::service_disconnected);
                    frame_write_deadline = DEADLINE;

                    try
                    {
                        easyvrui::REQUIRE_TRANSPORT(stream_size_record.cbMaximumMessage > ULONG{0u}, easyvrui::language_key_t::tls_operation_failed);
                        size_t count = min(size, static_cast<size_t>(stream_size_record.cbMaximumMessage));
                        size_t header_size = static_cast<size_t>(stream_size_record.cbHeader);
                        size_t trailer_size = static_cast<size_t>(stream_size_record.cbTrailer);
                        outgoing_record.resize((header_size + count) + trailer_size);
                        auto &record = outgoing_record;
                        memcpy(record.data() + header_size, data, count);
                        SecBuffer buffer_list[RECORD_BUFFER_COUNT]{};
                        buffer_list[0].BufferType = SECBUFFER_STREAM_HEADER;
                        buffer_list[0].pvBuffer = record.data();
                        buffer_list[0].cbBuffer = stream_size_record.cbHeader;
                        buffer_list[1].BufferType = SECBUFFER_DATA;
                        buffer_list[1].pvBuffer = record.data() + header_size;
                        buffer_list[1].cbBuffer = static_cast<ULONG>(count);
                        buffer_list[2].BufferType = SECBUFFER_STREAM_TRAILER;
                        buffer_list[2].pvBuffer = (record.data() + header_size) + count;
                        buffer_list[2].cbBuffer = stream_size_record.cbTrailer;
                        buffer_list[3].BufferType = SECBUFFER_EMPTY;
                        SecBufferDesc message{SECBUFFER_VERSION, static_cast<ULONG>(RECORD_BUFFER_COUNT), buffer_list};
                        require_tls(EncryptMessage(&context, 0u, &message, 0u));
                        context_lock.unlock();
                        size_t encrypted_size = (static_cast<size_t>(buffer_list[0].cbBuffer) + static_cast<size_t>(buffer_list[1].cbBuffer)) + static_cast<size_t>(buffer_list[2].cbBuffer);

                        if(!send_encrypted(record.data(), encrypted_size))
                        {
                            frame_write_deadline.reset();
                            return false;
                        }

                        data += count;
                        size -= count;
                        frame_write_deadline.reset();
                    }
                    catch(...)
                    {
                        frame_write_deadline.reset();
                        throw;
                    }
                }

                return true;
            }

            bool is_readable(uint32_t timeout_millisecond) const
            {
                if((plaintext_offset < plaintext.size()) || !encrypted.empty())
                {
                    return true;
                }

                return wait_socket_readable(timeout_millisecond);
            }

            void set_timeout(uint32_t timeout_millisecond)
            {
                DWORD duration = timeout_millisecond;
                int32_t receive_result = setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&duration), static_cast<int32_t>(sizeof(duration)));
                int32_t send_result = setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char *>(&duration), static_cast<int32_t>(sizeof(duration)));
                BOOL nodelay = TRUE;
                int32_t delay_result = setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *>(&nodelay), static_cast<int32_t>(sizeof(nodelay)));
                easyvrui::REQUIRE_TRANSPORT(((receive_result == 0) && (send_result == 0)) && (delay_result == 0), easyvrui::language_key_t::accepted_connection_configuration_failed);
                socket_timeout_millisecond = timeout_millisecond;
            }

            void shutdown() noexcept
            {
                stopped = true;
                handshake_ready.notify_all();

                if(socket != INVALID_SOCKET)
                {
                    ::shutdown(socket, SD_BOTH);
                }
            }

            void close() noexcept
            {
                stopped = true;
                handshake_ready.notify_all();

                if(closed.exchange(true))
                {
                    return;
                }

                if(socket != INVALID_SOCKET)
                {
                    closesocket(socket);
                    socket = INVALID_SOCKET;
                }
            }

            ~implementation()
            {
                close();

                if(SecIsValidHandle(&context))
                {
                    DeleteSecurityContext(&context);
                }

                if(credential_ready)
                {
                    FreeCredentialsHandle(&credential_handle);
                }
            }

            bool is_valid() const noexcept
            {
                return socket != INVALID_SOCKET;
            }
    };

    channel::channel() = default;

    channel::channel(uintptr_t native)
    {
        SOCKET socket = static_cast<SOCKET>(native);

        auto close_socket = [](const SOCKET *value)
        {
            if(*value != INVALID_SOCKET)
            {
                closesocket(*value);
            }
        };

        unique_ptr<const SOCKET, decltype(close_socket)> socket_owner(&socket, close_socket);
        state = make_unique<implementation>(socket);
        socket_owner.release();
        set_timeout(implementation::DEFAULT_SOCKET_TIMEOUT_MILLISECOND);
    }

    channel::channel(channel &&other) noexcept = default;
    channel::~channel() = default;
    channel &channel::operator=(channel &&other) noexcept = default;

    bool channel::is_valid() const noexcept
    {
        return (state != nullptr) && state->is_valid();
    }

    channel channel::connect(const string &host, uint16_t port, const string &public_key_fingerprint)
    {
        initialize();
        addrinfo address_hint{};
        address_hint.ai_family = AF_UNSPEC;
        address_hint.ai_socktype = SOCK_STREAM;
        address_hint.ai_protocol = IPPROTO_TCP;
        addrinfo *address_list = nullptr;
        string service = to_string(port);
        int32_t address_error = getaddrinfo(host.c_str(), service.c_str(), &address_hint, &address_list);
        unique_ptr<addrinfo, decltype(&freeaddrinfo)> address_owner(address_list, &freeaddrinfo);
        easyvrui::REQUIRE_TRANSPORT(address_error == 0, easyvrui::language_key_t::service_connection_failed, vector<string>{to_string(address_error)});
        SOCKET connected = INVALID_SOCKET;
        int32_t connection_error = 0;

        for(addrinfo *address = address_owner.get();address != nullptr;address = address->ai_next)
        {
            SOCKET candidate = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);

            if(candidate == INVALID_SOCKET)
            {
                connection_error = WSAGetLastError();
                continue;
            }

            if(implementation::connect_with_timeout(candidate, *address, connection_error))
            {
                connected = candidate;
                break;
            }

            closesocket(candidate);
        }

        easyvrui::REQUIRE_TRANSPORT(connected != INVALID_SOCKET, easyvrui::language_key_t::service_connection_failed, vector<string>{to_string(connection_error)});
        channel result(static_cast<uintptr_t>(connected));
        result.state->start_tls(host, public_key_fingerprint);
        return result;
    }

    optional<string> channel::read_payload() const
    {
        if(!is_valid())
        {
            return {};
        }

        array<uint8_t, sizeof(uint64_t)> header{};

        if(!state->read_exact(header.data(), header.size()))
        {
            return {};
        }

        uint64_t length = decode_frame_size(header);
        easyvrui::REQUIRE_TRANSPORT((length != 0u) && (length <= static_cast<uint64_t>(numeric_limits<size_t>::max())), easyvrui::language_key_t::invalid_frame_length);
        string payload;
        size_t byte_count = static_cast<size_t>(length);
        easyvrui::REQUIRE_TRANSPORT(byte_count <= payload.max_size(), easyvrui::language_key_t::invalid_frame_length);

        while(payload.size() < byte_count)
        {
            size_t offset = payload.size();
            size_t count = min(byte_count - offset, implementation::FRAME_READ_CHUNK_BYTE_COUNT);
            payload.resize(offset + count);

            if(!state->read_exact(reinterpret_cast<uint8_t *>(payload.data()) + offset, count))
            {
                return {};
            }
        }

        return payload;
    }

    optional<nlohmann::json> channel::read() const
    {
        auto payload = read_payload();

        if(!payload)
        {
            return {};
        }

        auto result = decode_json(*payload);
        easyvrui::REQUIRE_TRANSPORT(result.is_object(), easyvrui::language_key_t::json_object_required);
        return result;
    }

    bool channel::write_payload(span<const uint8_t> message) const
    {
        easyvrui::REQUIRE_TRANSPORT(!message.empty(), easyvrui::language_key_t::invalid_outgoing_frame_size);

        if(!is_valid())
        {
            return false;
        }

        auto header = encode_frame_size(static_cast<uint64_t>(message.size()));
        easyvrui::REQUIRE_TRANSPORT(message.size() <= (numeric_limits<size_t>::max() - header.size()), easyvrui::language_key_t::invalid_outgoing_frame_size);
        lock_guard lock(state->frame_mutex);
        auto &frame = state->outgoing_frame;
        frame.resize(header.size() + message.size());
        memcpy(frame.data(), header.data(), header.size());
        memcpy(frame.data() + header.size(), message.data(), message.size());
        return state->write_exact(frame.data(), frame.size());
    }

    bool channel::write_text(const string &message) const
    {
        return write_payload(span<const uint8_t>{reinterpret_cast<const uint8_t *>(message.data()), message.size()});
    }

    bool channel::write(const nlohmann::json &message) const
    {
        return write_text(encode_json(message));
    }

    void channel::set_timeout(uint32_t timeout_millisecond) const
    {
        if(is_valid())
        {
            state->set_timeout(timeout_millisecond);
        }
    }

    void channel::set_deadline(uint32_t timeout_millisecond) const
    {
        if(is_valid())
        {
            if(timeout_millisecond == 0u)
            {
                state->operation_deadline.reset();
            }
            else
            {
                state->operation_deadline = chrono::steady_clock::now() + chrono::milliseconds(timeout_millisecond);
            }
        }
    }

    void channel::shutdown() const noexcept
    {
        if(is_valid())
        {
            state->shutdown();
        }
    }

    void channel::close() noexcept
    {
        state.reset();
    }

    bool channel::wait_readable(uint32_t timeout_millisecond) const
    {
        return is_valid() && state->is_readable(timeout_millisecond);
    }
}