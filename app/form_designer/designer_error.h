#pragma once

#include "easyvr/common/error_diagnostic.h"
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>

class designer_error : public std::runtime_error, public easyvr::error_diagnostic
{
    private:
        const std::u32string KEY;

        static std::string get_detail(const std::u32string &key);

    public:
        designer_error(const std::u32string &key, std::string_view condition = {}, const std::source_location &location = std::source_location::current());
        const std::u32string &get_key() const;
};