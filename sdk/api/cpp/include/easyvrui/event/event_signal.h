#pragma once

#include "common/error.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <source_location>
#include <utility>
#include <vector>

namespace easyvrui
{
    class input_provider;

    template <typename source_type, typename... argument_type_list>
    class event_signal
    {
        private:
            using callback_type = std::function<void(source_type &, argument_type_list &...)>;

            struct handler_t
            {
                uint64_t token;
                std::shared_ptr<callback_type> callback;
                bool copy_on_dispatch;
            };

            friend class input_provider;
            uint64_t next_token = 1u;
            std::vector<handler_t> handler_list;

            std::vector<handler_t> get_dispatch_snapshot() const
            {
                auto snapshot = handler_list;

                for(auto &handler : snapshot)
                {
                    if(handler.copy_on_dispatch)
                    {
                        handler.callback = std::make_shared<callback_type>(*handler.callback);
                    }
                }

                return snapshot;
            }

            void call_with_lifetime(source_type &source, const std::weak_ptr<uint8_t> &owner, argument_type_list &...argument_list) const
            {
                auto current = get_dispatch_snapshot();

                for(const auto &handler : current)
                {
                    if(owner.expired())
                    {
                        return;
                    }

                    (*handler.callback)(source, argument_list...);
                }
            }

        public:
            uint64_t add(callback_type callback, bool copy_on_dispatch = false)
            {
                if(!callback)
                {
                    throw engine_error(error_key_t::event_handler_null, {}, std::source_location::current(), "static_cast<bool>(callback)");
                }

                uint64_t token = next_token++;
                handler_list.push_back(handler_t{token, std::make_shared<callback_type>(std::move(callback)), copy_on_dispatch});
                return token;
            }

            event_signal &operator+=(std::function<void(source_type &, argument_type_list &...)> callback)
            {
                add(std::move(callback));
                return *this;
            }

            bool remove(uint64_t token)
            {
                for(auto iterator = handler_list.begin();iterator != handler_list.end();iterator++)
                {
                    if(iterator->token == token)
                    {
                        handler_list.erase(iterator);
                        return true;
                    }
                }

                return false;
            }

            event_signal &operator-=(uint64_t token)
            {
                remove(token);
                return *this;
            }

            void clear()
            {
                handler_list.clear();
            }

            std::size_t get_size() const
            {
                return handler_list.size();
            }

            bool is_empty() const
            {
                return handler_list.empty();
            }

            void call(source_type &source, argument_type_list &...argument_list) const
            {
                auto current = get_dispatch_snapshot();

                for(const auto &handler : current)
                {
                    (*handler.callback)(source, argument_list...);
                }
            }
    };
}