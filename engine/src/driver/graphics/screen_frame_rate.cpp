#include "screen_frame_rate.h"

using namespace std;

void screen_frame_rate::discard_expired_frame(clock_type::time_point now)
{
    auto cutoff = now - SAMPLE_WINDOW;

    while(!sample_list.empty() && (sample_list.front().time <= cutoff))
    {
        frame_count -= sample_list.front().count;
        sample_list.pop_front();
    }
}

void screen_frame_rate::record_frame(clock_type::time_point now, uint64_t count)
{
    discard_expired_frame(now);
    sample_list.push_back({now, count});
    frame_count += count;
}

void screen_frame_rate::reset_frame_rate()
{
    sample_list.clear();
    frame_count = 0u;
}

double screen_frame_rate::get_frame_rate(clock_type::time_point now)
{
    discard_expired_frame(now);
    return static_cast<double>(frame_count) / chrono::duration<double>(SAMPLE_WINDOW).count();
}