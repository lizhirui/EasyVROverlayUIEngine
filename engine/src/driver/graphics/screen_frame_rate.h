#pragma once

#include <chrono>
#include <cstdint>
#include <deque>

class screen_frame_rate
{
    private:
        using clock_type = std::chrono::steady_clock;

        struct frame_sample_t
        {
            clock_type::time_point time;
            uint64_t count;
        };

        static constexpr auto SAMPLE_WINDOW = std::chrono::seconds{1};
        std::deque<frame_sample_t> sample_list;
        uint64_t frame_count = 0u;

        void discard_expired_frame(clock_type::time_point now);

    public:
        static constexpr auto REPORT_INTERVAL = std::chrono::milliseconds{500};
        static constexpr double REPORT_THRESHOLD = 0.1;

        void record_frame(clock_type::time_point now, uint64_t count = 1u);
        void reset_frame_rate();
        double get_frame_rate(clock_type::time_point now);
};