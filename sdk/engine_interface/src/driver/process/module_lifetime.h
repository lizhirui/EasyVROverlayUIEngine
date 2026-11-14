#pragma once

#include <memory>

class module_lifetime
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        module_lifetime();
        ~module_lifetime();
        module_lifetime(const module_lifetime &) = delete;
        module_lifetime &operator=(const module_lifetime &) = delete;
};