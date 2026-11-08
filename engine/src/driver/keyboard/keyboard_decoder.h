#pragma once

#include "keyboard_policy.h"
#include <cstdint>
#include <memory>
#include <string>

class keyboard_decoder
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        keyboard_decoder();
        keyboard_decoder(const keyboard_decoder &) = delete;
        ~keyboard_decoder();
        keyboard_decoder &operator=(const keyboard_decoder &) = delete;
        static std::u32string get_key_name(uint32_t key);
        void reset_state();
        std::u32string decode_text(const keyboard_packet_t &packet, uintptr_t layout = 0u);
};