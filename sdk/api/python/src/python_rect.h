#pragma once

#include "easyvrui/common/value.h"
#include <cstdint>
#include <memory>

namespace easyvrui
{
    class control;
}

class python_rect
{
    private:
        easyvrui::rectangle_t value;
        easyvrui::control *owner = nullptr;
        std::weak_ptr<uint8_t> lifetime;

        void set_value(const easyvrui::rectangle_t &next);

    public:
        explicit python_rect(const easyvrui::rectangle_t &value = easyvrui::rectangle_t{});
        explicit python_rect(easyvrui::control &owner);
        easyvrui::rectangle_t get_value() const;
        bool refers_to(const easyvrui::control &item) const;
        uint64_t get_left() const;
        void set_left(uint64_t coordinate);
        uint64_t get_top() const;
        void set_top(uint64_t coordinate);
        uint64_t get_width() const;
        void set_width(uint64_t size);
        uint64_t get_height() const;
        void set_height(uint64_t size);
};