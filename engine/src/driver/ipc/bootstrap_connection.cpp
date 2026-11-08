#include "bootstrap_connection.h"
#include "driver/ipc/ipc_transport.h"
#include "common/error.h"
#include <asio/buffer.hpp>
#include <asio/error.hpp>
#include <asio/error_code.hpp>
#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <asio/windows/overlapped_ptr.hpp>
#include <asio/windows/stream_handle.hpp>
#include <asio/write.hpp>
#include <Windows.h>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <system_error>

using namespace std;

class bootstrap_connection::implementation : public enable_shared_from_this<implementation>
{
    private:
        static constexpr uint32_t CLIENT_TIMEOUT_MILLISECOND = 5000u;
        asio::windows::stream_handle pipe;
        asio::steady_timer deadline;
        shared_ptr<const vector<uint8_t>> frame;
        connected_handler_t connected_handler;
        closed_handler_t closed_handler;
        uint8_t disconnect_probe = 0u;
        bool started = false;
        bool closed = false;

        void wait_for_disconnect()
        {
            pipe.async_read_some(asio::buffer(&disconnect_probe, sizeof(disconnect_probe)), [self = shared_from_this()](const asio::error_code &, size_t)
            {
                self->close();
            });
        }

        void handle_write_completed(const asio::error_code &error, size_t written) noexcept
        {
            if(closed)
            {
                return;
            }

            if(error || (written != frame->size()))
            {
                close();
                return;
            }

            try
            {
                wait_for_disconnect();
            }
            catch(...)
            {
                close();
            }
        }

        void start_deadline()
        {
            deadline.expires_after(chrono::milliseconds(CLIENT_TIMEOUT_MILLISECOND));

            deadline.async_wait([self = shared_from_this()](const asio::error_code &error)
            {
                if(!error)
                {
                    self->close();
                }
            });
        }

        void handle_connected(const asio::error_code &error) noexcept
        {
            if(closed)
            {
                return;
            }

            if(error)
            {
                close();
                return;
            }

            try
            {
                auto handler = move(connected_handler);

                if(handler)
                {
                    handler();
                }

                if(closed)
                {
                    return;
                }

                start_deadline();

                asio::async_write(pipe, asio::buffer(*frame), [self = shared_from_this()](const asio::error_code &write_error, size_t written)
                {
                    self->handle_write_completed(write_error, written);
                });
            }
            catch(...)
            {
                close();
            }
        }

    public:
        implementation(asio::io_context &context, uintptr_t native_pipe, shared_ptr<const vector<uint8_t>> frame) : pipe(context), deadline(context), frame(move(frame))
        {
            asio::error_code error;
            pipe.assign(reinterpret_cast<HANDLE>(native_pipe), error);

            if(error)
            {
                fail(error_key_t::bootstrap_publish_failed, to_string(error.value()));
            }
        }

        void close() noexcept
        {
            if(closed)
            {
                return;
            }

            closed = true;
            cancel_timer(deadline);
            asio::error_code ignored;
            pipe.cancel(ignored);
            pipe.close(ignored);
            connected_handler = {};
            auto handler = move(closed_handler);

            if(handler)
            {
                try
                {
                    handler();
                }
                catch(...)
                {
                }
            }
        }

        ~implementation()
        {
            close();
        }

        void start(connected_handler_t accepted, closed_handler_t finished)
        {
            REQUIRE(!closed, error_key_t::service_stopped);
            REQUIRE(!started, error_key_t::service_already_started);
            connected_handler = move(accepted);
            closed_handler = move(finished);
            started = true;

            asio::windows::overlapped_ptr operation(pipe.get_executor(), [self = shared_from_this()](const asio::error_code &error, size_t)
            {
                self->handle_connected(error);
            });

            if(ConnectNamedPipe(pipe.native_handle(), operation.get()))
            {
                operation.release();
                return;
            }

            DWORD status = GetLastError();

            if(status == static_cast<DWORD>(ERROR_IO_PENDING))
            {
                operation.release();
                return;
            }

            if(status == static_cast<DWORD>(ERROR_PIPE_CONNECTED))
            {
                status = static_cast<DWORD>(ERROR_SUCCESS);
            }

            operation.complete(asio::error_code(static_cast<int32_t>(status), asio::error::get_system_category()), 0u);
        }
};

bootstrap_connection::bootstrap_connection(asio::io_context &context, uintptr_t pipe, shared_ptr<const vector<uint8_t>> frame) : state(make_shared<implementation>(context, pipe, move(frame)))
{
}

void bootstrap_connection::close() noexcept
{
    state->close();
}

bootstrap_connection::~bootstrap_connection()
{
    close();
}

void bootstrap_connection::start(connected_handler_t connected, closed_handler_t closed)
{
    state->start(move(connected), move(closed));
}