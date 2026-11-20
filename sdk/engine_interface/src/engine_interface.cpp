#include "engine_interface.h"
#include "easyvrui/localization/require.h"
#include "client_session.h"
#include "json_encode.h"
#include "text_engine.h"
#include "easyvrui/localization/error.h"
#include "easyvrui/serialization/error_encode.h"
#include <json.hpp>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <memory>
#include <span>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std;

class engine_interface
{
    private:
        static constexpr int32_t SUCCESS_STATUS = 0;
        static constexpr int32_t CLOSED_STATUS = 1;
        static constexpr int32_t FAILURE_STATUS = -1;
        static constexpr char UNKNOWN_ERROR_PAYLOAD[] = "{\n    \"language_key\": \"error.unknown\"\n}";
        static thread_local string last_error;

        static void set_error(const exception &error, const source_location &location) noexcept
        {
            try
            {
                last_error = wire::encode_json(easyvrui::encode_error_payload(error, location));
            }
            catch(...)
            {
                last_error.clear();
            }
        }

        template <typename callback_type>
        static int32_t invoke(callback_type callback) noexcept
        {
            try
            {
                return callback();
            }
            catch(const exception &error)
            {
                set_error(error, source_location::current());
            }
            catch(...)
            {
                last_error.clear();
            }

            return FAILURE_STATUS;
        }

        static client_session &get_client(void *client)
        {
            easyvrui::REQUIRE_TRANSPORT(client != nullptr, easyvrui::language_key_t::service_disconnected);
            return *static_cast<client_session *>(client);
        }

        static void set_buffer(engine_interface_buffer_t *result, string_view value)
        {
            easyvrui::REQUIRE_TRANSPORT(result != nullptr, easyvrui::language_key_t::invalid_frame_length);
            auto buffer = make_unique<uint8_t[]>(value.size());

            if(!value.empty())
            {
                memcpy(buffer.get(), value.data(), value.size());
            }

            result->data = buffer.release();
            result->size = value.size();
        }

        static text_engine &get_text_engine()
        {
            static thread_local text_engine instance;
            return instance;
        }

        static u32string_view get_text(const char32_t *text, size_t count)
        {
            if((text == nullptr) && (count != 0u))
            {
                throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::operation_failed);
            }

            return (count == 0u) ? u32string_view{} : u32string_view(text, count);
        }

        static void require_font(const engine_interface_font_t *font)
        {
            if((font == nullptr) || (font->size == 0u))
            {
                throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::operation_failed);
            }
        }

    public:
        static int32_t open_client(const char32_t *name, size_t name_size, void **client) noexcept
        {
            return invoke([&]()
            {
                easyvrui::REQUIRE_TRANSPORT(client != nullptr, easyvrui::language_key_t::service_disconnected);
                *client = nullptr;
                auto result = make_unique<client_session>(u32string(get_text(name, name_size)));
                *client = result.release();
                return SUCCESS_STATUS;
            });
        }

        static int32_t get_identity(void *client, engine_interface_buffer_t *result) noexcept
        {
            return invoke([&]()
            {
                auto &link = get_client(client);
                set_buffer(result, link.get_identity());
                return SUCCESS_STATUS;
            });
        }

        static int32_t receive_message(void *client, engine_interface_buffer_t *result) noexcept
        {
            return invoke([&]()
            {
                auto payload = get_client(client).receive();

                if(!payload)
                {
                    return CLOSED_STATUS;
                }

                set_buffer(result, (*payload));
                return SUCCESS_STATUS;
            });
        }

        static int32_t send_message(void *client, const uint8_t *data, size_t size) noexcept
        {
            return invoke([&]()
            {
                easyvrui::REQUIRE_TRANSPORT((data != nullptr) && (size != 0u), easyvrui::language_key_t::invalid_outgoing_frame_size);
                get_client(client).send(span<const uint8_t>{data, size});
                return SUCCESS_STATUS;
            });
        }

        static int32_t measure_text(const char32_t *text, size_t count, const engine_interface_font_t *font, double *width) noexcept
        {
            return invoke([&]()
            {
                require_font(font);

                if(width == nullptr)
                {
                    throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::operation_failed);
                }

                *width = get_text_engine().measure(get_text(text, count), get_text(font->family, font->family_size), font->size, font->bold, font->italic);
                return SUCCESS_STATUS;
            });
        }

        static int32_t get_text_index(const char32_t *text, size_t count, const engine_interface_font_t *font, double x, uint64_t *index) noexcept
        {
            return invoke([&]()
            {
                require_font(font);

                if(index == nullptr)
                {
                    throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::operation_failed);
                }

                *index = get_text_engine().get_text_index(get_text(text, count), get_text(font->family, font->family_size), font->size, font->bold, font->italic, x);
                return SUCCESS_STATUS;
            });
        }

        static int32_t get_grapheme_boundary_list(const char32_t *text, size_t count, engine_interface_buffer_t *result) noexcept
        {
            return invoke([&]()
            {
                auto boundary_list = get_text_engine().get_grapheme_boundary_list(get_text(text, count));
                set_buffer(result, string_view(reinterpret_cast<const char *>(boundary_list.data()), boundary_list.size() * sizeof(uint64_t)));
                return SUCCESS_STATUS;
            });
        }

        static const char *get_last_error() noexcept
        {
            return last_error.empty() ? UNKNOWN_ERROR_PAYLOAD : last_error.c_str();
        }
};

thread_local string engine_interface::last_error;

int32_t engine_interface_open(const char32_t *name, size_t name_size, void **client) noexcept
{
    return engine_interface::open_client(name, name_size, client);
}

int32_t engine_interface_get_identity(void *client, engine_interface_buffer_t *result) noexcept
{
    return engine_interface::get_identity(client, result);
}

int32_t engine_interface_receive(void *client, engine_interface_buffer_t *result) noexcept
{
    return engine_interface::receive_message(client, result);
}

int32_t engine_interface_send(void *client, const uint8_t *data, size_t size) noexcept
{
    return engine_interface::send_message(client, data, size);
}

void engine_interface_shutdown(void *client) noexcept
{
    if(client != nullptr)
    {
        static_cast<client_session *>(client)->shutdown();
    }
}

void engine_interface_close(void *client) noexcept
{
    delete static_cast<client_session *>(client);
}

void engine_interface_release_buffer(engine_interface_buffer_t *buffer) noexcept
{
    if(buffer != nullptr)
    {
        delete[] buffer->data;
        *buffer = engine_interface_buffer_t{};
    }
}

const char *engine_interface_get_last_error() noexcept
{
    return engine_interface::get_last_error();
}

int32_t engine_interface_measure_text(const char32_t *text, size_t count, const engine_interface_font_t *font, double *width) noexcept
{
    return engine_interface::measure_text(text, count, font, width);
}

int32_t engine_interface_get_text_index(const char32_t *text, size_t count, const engine_interface_font_t *font, double x, uint64_t *index) noexcept
{
    return engine_interface::get_text_index(text, count, font, x, index);
}

int32_t engine_interface_get_grapheme_boundary_list(const char32_t *text, size_t count, engine_interface_buffer_t *result) noexcept
{
    return engine_interface::get_grapheme_boundary_list(text, count, result);
}