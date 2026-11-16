#pragma once

#include "engine_interface_api.h"
#include <memory>
#include <string>

namespace easyvrui
{
    class process_instance
    {
        private:
            class implementation;
            std::unique_ptr<implementation> state;

        public:
            ENGINE_INTERFACE_API explicit process_instance(const std::u32string &name);
            ENGINE_INTERFACE_API ~process_instance();
            process_instance(const process_instance &) = delete;
            process_instance &operator=(const process_instance &) = delete;
            ENGINE_INTERFACE_API bool get_acquired() const;
    };
}