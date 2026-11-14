#pragma once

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
        std::function<bool(std::span<const uint8_t>)> write_image;
        std::vector<uint8_t> pending_data;
        std::size_t attempt_count = 0u;
        std::chrono::steady_clock::time_point next_attempt;
        std::chrono::steady_clock::time_point deadline;

        explicit clipboard_image_writer(std::function<bool(std::span<const uint8_t>)> writer);

    public:
        clipboard_image_writer();
        static std::vector<uint8_t> encode_dib(const screenshot_image_t &image);
        void submit_image(const screenshot_image_t &image, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
        bool get_pending() const;
        void cancel_image();
        void update(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
};