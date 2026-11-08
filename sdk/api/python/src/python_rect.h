#pragma once

#include "easyvr/common/value.h"
#include <cstdint>
#include <memory>

namespace easyvr
{
    class control;
}

class python_rect
{
    private:
        easyvr::rectangle_t value;
        std::shared_ptr<easyvr::control> owner;
        bool attached = false;

        void set_value(const easyvr::rectangle_t &next);

    public:
        explicit python_rect(const easyvr::rectangle_t &value = easyvr::rectangle_t{});
        explicit python_rect(const std::shared_ptr<easyvr::control> &owner);
        easyvr::rectangle_t get_value() const;
        uint64_t get_left() const;
        void set_left(uint64_t coordinate);
        uint64_t get_top() const;
        void set_top(uint64_t coordinate);
        uint64_t get_width() const;
        void set_width(uint64_t size);
        uint64_t get_height() const;
        void set_height(uint64_t size);
};