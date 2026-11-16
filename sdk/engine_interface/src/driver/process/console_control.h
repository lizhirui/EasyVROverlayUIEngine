#pragma once

namespace easyvrui
{
    class console_control
    {
        private:
            class implementation;

        public:
            console_control();
            ~console_control();
            console_control(const console_control &) = delete;
            console_control &operator=(const console_control &) = delete;
    };
}