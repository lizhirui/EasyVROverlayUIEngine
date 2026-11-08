#include "tls_connection.h"
#include "tls_server.h"
#include "tls_server_credential.h"
#include "common/error.h"
#include "ipc_security.h"
#include "ipc_transport.h"
#include <asio/awaitable.hpp>
#include <asio/buffer.hpp>
#include <asio/experimental/awaitable_operators.hpp>
#include <asio/redirect_error.hpp>
#include <asio/steady_timer.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <winsock2.h>
#include <Windows.h>
#include <winternl.h>
#include <schannel.h>
#include <security.h>
#include <string>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <chrono>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>
#include <variant>
#include <system_error>

using namespace std;

class tls_connection::implementation : public enable_shared_from_this<implementation>
{
    private:
        static constexpr size_t RECEIVE_BLOCK_SIZE = 16384u;
        static constexpr size_t RECORD_BUFFER_COUNT = 4u;
        static constexpr size_t HANDSHAKE_BUFFER_COUNT = 2u;
        static constexpr uint32_t HANDSHAKE_TIMEOUT_MILLISECOND = 5000u;
        static constexpr ULONG REQUEST_FLAG_MASK = ((((ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_CONFIDENTIALITY) | ASC_REQ_EXTENDED_ERROR) | ASC_REQ_REPLAY_DETECT) | ASC_REQ_SEQUENCE_DETECT) | ASC_REQ_STREAM;
        shared_ptr<asio::ip::tcp::socket> socket;
        shared_ptr<tls_server_credential> tls_credential;
        asio::steady_timer write_ready;
        asio::steady_timer handshake_deadline;
        uint64_t handshake_generation = 0u;
        CtxtHandle context{};
        SecPkgContext_StreamSizes stream_size{};
        vector<uint8_t> encrypted;
        vector<uint8_t> plaintext;
        size_t plaintext_offset = 0u;
        bool context_ready = false;
        bool closed = false;
        bool writing = false;
        bool negotiating = false;

        class write_scope
        {
            private:
                implementation &owner;

            public:
                explicit write_scope(implementation &owner) : owner(owner)
                {
                }

                write_scope(const write_scope &) = delete;
                write_scope &operator=(const write_scope &) = delete;

                ~write_scope()
                {
                    owner.release_write();
                }
        };

        void release_write() noexcept
        {
            writing = false;
            cancel_timer(write_ready);
        }

        asio::awaitable<asio::error_code> wait_write_ready()
        {
            asio::error_code error;
            co_await write_ready.async_wait(asio::redirect_error(asio::use_awaitable, error));
            co_return error;
        }

        asio::awaitable<void> acquire_write(bool handshake)
        {
            while(writing || (negotiating && !handshake))
            {
                REQUIRE(!closed, error_key_t::service_stopped);
                asio::error_code error;

                if(handshake && writing)
                {
                    auto result = co_await asio::experimental::awaitable_operators::operator||(receive_encrypted(), wait_write_ready());

                    if(result.index() == 0u)
                    {
                        REQUIRE(get<0u>(result), error_key_t::tls_operation_failed);
                    }
                    else
                    {
                        error = get<1u>(result);
                    }
                }
                else
                {
                    error = co_await wait_write_ready();
                }

                REQUIRE(!error || (error == asio::error::operation_aborted), error_key_t::timer_wait_failed, to_string(error.value()));
            }

            REQUIRE(!closed, error_key_t::service_stopped);
            writing = true;
        }

        void cancel_handshake_deadline() noexcept
        {
            handshake_generation++;
            cancel_timer(handshake_deadline);
        }

        void start_handshake_deadline()
        {
            handshake_generation++;
            uint64_t generation = handshake_generation;
            handshake_deadline.expires_after(chrono::milliseconds(HANDSHAKE_TIMEOUT_MILLISECOND));

            handshake_deadline.async_wait([weak = weak_from_this(), generation](const asio::error_code &error)
            {
                if(error)
                {
                    return;
                }

                if(auto self = weak.lock(); self && (self->handshake_generation == generation))
                {
                    self->close();
                }
            });
        }

        asio::awaitable<bool> receive_encrypted()
        {
            array<uint8_t, RECEIVE_BLOCK_SIZE> block{};
            asio::error_code error;
            size_t count = co_await socket->async_read_some(asio::buffer(block), asio::redirect_error(asio::use_awaitable, error));

            if(count > 0u)
            {
                encrypted.insert(encrypted.end(), block.begin(), block.begin() + static_cast<ptrdiff_t>(count));
            }

            co_return !error && (count > 0u);
        }

        asio::awaitable<bool> send_encrypted(const void *data, size_t size)
        {
            asio::error_code error;
            size_t sent = co_await asio::async_write(*socket, asio::buffer(data, size), asio::redirect_error(asio::use_awaitable, error));
            co_return !error && (sent == size);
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

            REQUIRE(extra <= encrypted.size(), error_key_t::tls_operation_failed);
            vector<uint8_t> remaining((encrypted.end() - static_cast<ptrdiff_t>(extra)), encrypted.end());
            encrypted = move(remaining);
        }

        asio::awaitable<bool> decrypt_next()
        {
            for(;;)
            {
                if(encrypted.empty() && !(co_await receive_encrypted()))
                {
                    co_return false;
                }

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
                    if(!(co_await receive_encrypted()))
                    {
                        co_return false;
                    }

                    continue;
                }

                if(status == SEC_I_CONTEXT_EXPIRED)
                {
                    co_return false;
                }

                if((status != SEC_E_OK) && (status != SEC_I_RENEGOTIATE))
                {
                    fail(error_key_t::tls_operation_failed, to_string(status));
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
                    co_await handshake();
                }

                if(!plaintext.empty())
                {
                    co_return true;
                }
            }
        }

        asio::awaitable<void> run_handshake()
        {
            ULONG attribute_flag_mask = 0u;
            TimeStamp expiry{};
            bool pending_input = context_ready;

            for(;;)
            {
                if((encrypted.empty() && !pending_input) && !(co_await receive_encrypted()))
                {
                    fail(error_key_t::tls_operation_failed);
                }

                pending_input = false;
                SecBuffer input_buffer_list[HANDSHAKE_BUFFER_COUNT]{};
                input_buffer_list[0].BufferType = SECBUFFER_TOKEN;
                input_buffer_list[0].pvBuffer = encrypted.data();
                input_buffer_list[0].cbBuffer = static_cast<ULONG>(encrypted.size());
                input_buffer_list[1].BufferType = SECBUFFER_EMPTY;
                SecBufferDesc input{SECBUFFER_VERSION, static_cast<ULONG>(HANDSHAKE_BUFFER_COUNT), input_buffer_list};
                SecBuffer output_buffer{};
                output_buffer.BufferType = SECBUFFER_TOKEN;
                SecBufferDesc output{SECBUFFER_VERSION, 1u, &output_buffer};
                SECURITY_STATUS status = AcceptSecurityContext(static_cast<CredHandle *>(tls_credential->get_native_handle()), context_ready ? &context : nullptr, &input, REQUEST_FLAG_MASK, SECURITY_NATIVE_DREP, &context, &output, &attribute_flag_mask, &expiry);
                unique_ptr<void, decltype(&FreeContextBuffer)> output_memory(output_buffer.pvBuffer, &FreeContextBuffer);

                if((status == SEC_I_COMPLETE_NEEDED) || (status == SEC_I_COMPLETE_AND_CONTINUE))
                {
                    REQUIRE_SECURITY_STATUS(static_cast<int32_t>(CompleteAuthToken(&context, &output)));
                }

                if(output_buffer.cbBuffer > ULONG{0u})
                {
                    bool sent = co_await send_encrypted(output_buffer.pvBuffer, static_cast<size_t>(output_buffer.cbBuffer));

                    if(!sent)
                    {
                        fail(error_key_t::tls_operation_failed);
                    }
                }

                if(status == SEC_E_INCOMPLETE_MESSAGE)
                {
                    if(!(co_await receive_encrypted()))
                    {
                        fail(error_key_t::tls_operation_failed);
                    }

                    continue;
                }

                bool complete = (status == SEC_E_OK) || (status == SEC_I_COMPLETE_NEEDED);
                bool continuing = (status == SEC_I_CONTINUE_NEEDED) || (status == SEC_I_COMPLETE_AND_CONTINUE);

                if(!complete && !continuing)
                {
                    fail(error_key_t::tls_operation_failed, to_string(status));
                }

                context_ready = true;
                preserve_extra(input_buffer_list, HANDSHAKE_BUFFER_COUNT);

                if(complete)
                {
                    break;
                }
            }

            REQUIRE_SECURITY_STATUS(static_cast<int32_t>(QueryContextAttributesW(&context, SECPKG_ATTR_STREAM_SIZES, &stream_size)));
        }

    public:
        implementation(shared_ptr<asio::ip::tcp::socket> accepted_socket, shared_ptr<tls_server_credential> tls_credential) : socket(move(accepted_socket)), tls_credential(move(tls_credential)), write_ready(socket->get_executor()), handshake_deadline(socket->get_executor())
        {
            SecInvalidateHandle(&context);
            write_ready.expires_at(asio::steady_timer::time_point::max());
        }

        asio::awaitable<void> handshake()
        {
            REQUIRE(!closed && !negotiating, error_key_t::service_stopped);
            negotiating = true;

            try
            {
                start_handshake_deadline();
                co_await acquire_write(true);
                write_scope scope(*this);
                co_await run_handshake();
                cancel_handshake_deadline();
                negotiating = false;
            }
            catch(...)
            {
                close();
                throw;
            }
        }

        asio::awaitable<bool> read_exact(uint8_t *data, size_t size)
        {
            REQUIRE(!closed && context_ready, error_key_t::service_stopped);

            while(size > 0u)
            {
                if(plaintext_offset == plaintext.size())
                {
                    if(!(co_await decrypt_next()))
                    {
                        co_return false;
                    }
                }

                size_t available = plaintext.size() - plaintext_offset;
                size_t count = min(size, available);
                memcpy(data, plaintext.data() + plaintext_offset, count);
                data += count;
                size -= count;
                plaintext_offset += count;
            }

            co_return true;
        }

        asio::awaitable<bool> write_exact(const uint8_t *data, size_t size)
        {
            REQUIRE(!closed && context_ready, error_key_t::service_stopped);
            REQUIRE(stream_size.cbMaximumMessage > 0u, error_key_t::tls_operation_failed);

            while(size > 0u)
            {
                co_await acquire_write(false);
                write_scope scope(*this);
                size_t count = min(size, static_cast<size_t>(stream_size.cbMaximumMessage));
                size_t header_size = static_cast<size_t>(stream_size.cbHeader);
                size_t trailer_size = static_cast<size_t>(stream_size.cbTrailer);
                vector<uint8_t> record((header_size + count) + trailer_size);
                memcpy(record.data() + header_size, data, count);
                SecBuffer buffer_list[RECORD_BUFFER_COUNT]{};
                buffer_list[0].BufferType = SECBUFFER_STREAM_HEADER;
                buffer_list[0].pvBuffer = record.data();
                buffer_list[0].cbBuffer = stream_size.cbHeader;
                buffer_list[1].BufferType = SECBUFFER_DATA;
                buffer_list[1].pvBuffer = record.data() + header_size;
                buffer_list[1].cbBuffer = static_cast<ULONG>(count);
                buffer_list[2].BufferType = SECBUFFER_STREAM_TRAILER;
                buffer_list[2].pvBuffer = (record.data() + header_size) + count;
                buffer_list[2].cbBuffer = stream_size.cbTrailer;
                buffer_list[3].BufferType = SECBUFFER_EMPTY;
                SecBufferDesc message{SECBUFFER_VERSION, static_cast<ULONG>(RECORD_BUFFER_COUNT), buffer_list};
                REQUIRE_SECURITY_STATUS(static_cast<int32_t>(EncryptMessage(&context, 0u, &message, 0u)));
                size_t encrypted_size = (static_cast<size_t>(buffer_list[0].cbBuffer) + static_cast<size_t>(buffer_list[1].cbBuffer)) + static_cast<size_t>(buffer_list[2].cbBuffer);

                if(!(co_await send_encrypted(record.data(), encrypted_size)))
                {
                    co_return false;
                }

                data += count;
                size -= count;
            }

            co_return true;
        }

        void close() noexcept
        {
            if(closed)
            {
                return;
            }

            closed = true;
            cancel_handshake_deadline();
            cancel_timer(write_ready);
            asio::error_code ignored;
            socket->cancel(ignored);
            socket->shutdown(asio::ip::tcp::socket::shutdown_both, ignored);
            socket->close(ignored);
        }

        ~implementation()
        {
            close();

            if(SecIsValidHandle(&context))
            {
                DeleteSecurityContext(&context);
            }
        }
};

tls_connection::tls_connection(shared_ptr<asio::ip::tcp::socket> socket, const tls_server &server) : state(make_shared<implementation>(move(socket), server.get_tls_credential()))
{
}

tls_connection::tls_connection(tls_connection &&other) noexcept = default;

tls_connection::~tls_connection()
{
    if(state)
    {
        state->close();
    }
}

tls_connection &tls_connection::operator=(tls_connection &&other) noexcept = default;

asio::awaitable<void> tls_connection::handshake()
{
    return state->handshake();
}

asio::awaitable<bool> tls_connection::read_exact(uint8_t *data, size_t size)
{
    return state->read_exact(data, size);
}

asio::awaitable<bool> tls_connection::write_exact(const uint8_t *data, size_t size)
{
    return state->write_exact(data, size);
}

void tls_connection::close() noexcept
{
    state->close();
}