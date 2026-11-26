#include "configuration_file.h"
#include "../application_support.h"
#include <Windows.h>
#include <algorithm>
#include <limits>

using namespace std;

class configuration_file::implementation
{
    private:
        filesystem::path target;
        filesystem::path temporary;
        HANDLE lock = INVALID_HANDLE_VALUE;

    public:
        explicit implementation(const filesystem::path &path) : target(path), temporary(path)
        {
            temporary += L".tmp";
            auto lock_path = target;
            lock_path += L".lock";
            lock = CreateFileW(lock_path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            FILE_MANAGER_REQUIRE(lock != INVALID_HANDLE_VALUE, easyvrui::error_key_t::operation_failed, "CreateFileW");
            OVERLAPPED offset{};

            if(!LockFileEx(lock, LOCKFILE_EXCLUSIVE_LOCK, 0u, 1u, 0u, &offset))
            {
                CloseHandle(lock);
                FILE_MANAGER_REQUIRE(false, easyvrui::error_key_t::operation_failed, "LockFileEx");
            }
        }

        ~implementation()
        {
            DeleteFileW(temporary.c_str());
            CloseHandle(lock);
        }

        void replace_file(string_view content)
        {
            DeleteFileW(temporary.c_str());
            HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0u, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            FILE_MANAGER_REQUIRE(file != INVALID_HANDLE_VALUE, easyvrui::error_key_t::operation_failed, "create temporary configuration");
            unique_ptr<void, decltype(&CloseHandle)> output(file, CloseHandle);

            while(!content.empty())
            {
                DWORD size = static_cast<DWORD>(min(content.size(), static_cast<size_t>(numeric_limits<DWORD>::max())));
                DWORD written = 0u;
                FILE_MANAGER_REQUIRE(WriteFile(output.get(), content.data(), size, &written, nullptr) && (written == size), easyvrui::error_key_t::operation_failed, "write configuration");
                content.remove_prefix(written);
            }

            FILE_MANAGER_REQUIRE(FlushFileBuffers(output.get()) != FALSE, easyvrui::error_key_t::operation_failed, "flush configuration");
            FILE_MANAGER_REQUIRE(CloseHandle(output.release()) != FALSE, easyvrui::error_key_t::operation_failed, "close configuration");
            FILE_MANAGER_REQUIRE(MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE, easyvrui::error_key_t::operation_failed, "MoveFileExW");
        }
};

configuration_file::configuration_file(const filesystem::path &path) : state(make_unique<implementation>(path))
{
}

configuration_file::~configuration_file() = default;

void configuration_file::replace_file(string_view content)
{
    state->replace_file(content);
}