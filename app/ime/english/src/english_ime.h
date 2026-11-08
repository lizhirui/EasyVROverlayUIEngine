#pragma once

#include "easyvr/input/input_provider.h"
#include <string>
#include <unordered_map>

class english_ime : public easyvr::input_provider
{
    private:
        static constexpr char32_t SPACE_KEY[] = U"Space";
        std::unordered_map<std::u32string, bool> key_consumption_map;

    protected:
        void process_input(easyvr::input_event_t &event) override;
        void process_drain() override;
};