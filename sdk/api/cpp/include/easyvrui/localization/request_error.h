#pragma once

#include "common/error_diagnostic.h"
#include "engine_interface_api.h"
#include <stdexcept>
#include <string>
#include <vector>

namespace easyvrui
{
    class request_error : public error_diagnostic, public std::runtime_error
    {
        private:
            std::string language_key;
            std::vector<std::string> argument_list;

        public:
            ENGINE_INTERFACE_API request_error(std::string language_key, std::string message, std::vector<std::string> argument_list, error_diagnostic diagnostic);
            ENGINE_INTERFACE_API const std::string &get_language_key() const;
            ENGINE_INTERFACE_API const std::vector<std::string> &get_argument_list() const;
    };
}