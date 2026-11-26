#include "process_instance.h"
#include "../application_support.h"
#include <easyvrui.h>
#include <Windows.h>
#include <cstdint>
#include <memory>

using namespace std;

class process_instance::implementation
{
    private:
        friend class process_instance;
        HANDLE handle = INVALID_HANDLE_VALUE;
        bool acquired = false;

    public:
        explicit implementation(const filesystem::path &directory)
        {
            filesystem::create_directories(directory);
            auto path = directory / L".easyvrui.lock";
            handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0u, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            const DWORD STATUS = GetLastError();
            acquired = handle != INVALID_HANDLE_VALUE;
            JAPANESE_IME_REQUIRE(acquired || (STATUS == ERROR_SHARING_VIOLATION), easyvrui::error_key_t::operation_failed, "open IME data lock");
        }

        ~implementation()
        {
            if(acquired)
            {
                CloseHandle(handle);
            }
        }
};

process_instance::process_instance(const filesystem::path &directory) : state(make_unique<implementation>(directory))
{
}

process_instance::~process_instance() = default;

bool process_instance::get_acquired() const
{
    return state->acquired;
}