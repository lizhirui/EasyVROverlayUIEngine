#pragma once

#include "clipboard.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

struct screenshot_image_t;

class clipboard_image_writer
{
    private:
        friend class screenshot_probe;
        static constexpr std::size_t MAXIMUM_ATTEMPT_COUNT = 16u;
        static constexpr std::chrono::milliseconds RETRY_INTERVAL{25};
        static constexpr std::chrono::milliseconds RETRY_TIMEOUT{500};
        std::function<bool(const clipboard_image_data_t &)> write_image;
        clipboard_image_data_t pending_data;
        std::size_t attempt_count = 0u;
        std::chrono::steady_clock::time_point next_attempt;
        std::chrono::steady_clock::time_point deadline;

        static std::vector<uint8_t> encode_legacy_dib(const screenshot_image_t &image);
        static std::vector<uint8_t> encode_png(const screenshot_image_t &image, std::span<uint8_t> pixel);
        explicit clipboard_image_writer(std::function<bool(const clipboard_image_data_t &)> writer);

    public:
        clipboard_image_writer();
        static std::vector<uint8_t> encode_dib(const screenshot_image_t &image);
        void submit_image(const screenshot_image_t &image, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        bool get_pending() const;
        void cancel_image();
        bool update(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
};