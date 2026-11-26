#include "configuration_lock.h"
#include "../application_support.h"
#include <Windows.h>

using namespace std;

class configuration_lock::implementation
{
    private:
        HANDLE handle;

    public:
        explicit implementation(filesystem::path path)
        {
            path += L".lock";
            handle = CreateFileW(path.c_str(), GENERIC_WRITE, 0u, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            EASYVRSCREEN_REQUIRE(handle != INVALID_HANDLE_VALUE, easyvrui::error_key_t::operation_failed);
        }

        ~implementation()
        {
            CloseHandle(handle);
        }
};

configuration_lock::configuration_lock(const filesystem::path &path) : state(make_unique<implementation>(path))
{
}

configuration_lock::~configuration_lock() = default;