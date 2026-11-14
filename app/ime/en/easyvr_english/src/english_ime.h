#pragma once

#include "easyvr/input/input_provider.h"
#include <string>
#include <unordered_map>

class english_ime : public easyvr::input_provider
{
    private:
        struct key_state_t
        {
            easyvr::input_event_t event;
            bool consumed = false;
        };

        std::unordered_map<std::u32string, key_state_t> key_state_map;

    protected:
        void process_input(easyvr::input_event_t &event) override;
        void process_drain() override;
};