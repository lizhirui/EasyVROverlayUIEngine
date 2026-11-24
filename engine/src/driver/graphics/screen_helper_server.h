#pragma once

#include <cstdint>
#include <memory>
#include <string>

class screen_helper_server
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;
        friend class screen_helper_desktop_probe;

    public:
        screen_helper_server(std::wstring pipe_name, uint32_t engine_process_id, uint64_t engine_creation_time);
        screen_helper_server(const screen_helper_server &) = delete;
        ~screen_helper_server();
        screen_helper_server &operator=(const screen_helper_server &) = delete;
        int32_t run();
};