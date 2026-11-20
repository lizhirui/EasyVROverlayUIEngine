#include "process_instance.h"
#include "easyvrui/common/require.h"
#include "easyvrui/common/error.h"
#include <Windows.h>
#include <cstdint>
#include <memory>
#include <string>

using namespace std;

namespace easyvrui
{
    class process_instance::implementation
    {
        private:
            friend class process_instance;
            HANDLE handle = nullptr;
            bool acquired = false;

        public:
            explicit implementation(const u32string &name)
            {
                REQUIRE(!name.empty(), error_key_t::name_invalid);
                wstring mutex_name = L"Local\\EasyVRUI.Application.";
                static constexpr wchar_t HEX_DIGIT[] = L"0123456789abcdef";
                static constexpr uint32_t HEX_BITS = 4u;
                static constexpr uint32_t HEX_MASK = 15u;

                for(char32_t character : name)
                {
                    for(uint32_t shift = 32u;shift > 0u;)
                    {
                        shift -= HEX_BITS;
                        mutex_name += HEX_DIGIT[((static_cast<uint32_t>(character) >> shift) & HEX_MASK)];
                    }
                }

                handle = CreateMutexW(nullptr, FALSE, mutex_name.c_str());
                DWORD status = GetLastError();
                REQUIRE(handle != nullptr, error_key_t::operation_failed);
                acquired = status != ERROR_ALREADY_EXISTS;

                if(!acquired)
                {
                    CloseHandle(handle);
                    handle = nullptr;
                }
            }

            ~implementation()
            {
                if(handle != nullptr)
                {
                    CloseHandle(handle);
                }
            }
    };

    process_instance::process_instance(const u32string &name) : state(make_unique<implementation>(name))
    {
    }

    process_instance::~process_instance() = default;

    bool process_instance::get_acquired() const
    {
        return state->acquired;
    }
}