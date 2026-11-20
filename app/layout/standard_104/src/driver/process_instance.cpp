#include "process_instance.h"
#include "../application_support.h"
#include <easyvrui.h>
#include <Windows.h>
#include <cstdint>
#include <memory>
#include <string>

using namespace std;

class process_instance::implementation
{
    private:
        friend class process_instance;
        static constexpr wchar_t MUTEX_NAME_PREFIX[] = L"Local\\EasyVRUI.Application.";
        static constexpr wchar_t HEX_DIGIT[] = L"0123456789abcdef";
        static constexpr uint32_t CHARACTER_BIT_COUNT = 32u;
        static constexpr uint32_t HEX_BIT_COUNT = 4u;
        static constexpr uint32_t HEX_MASK = 0x0fu;
        HANDLE handle = nullptr;
        bool acquired = false;

    public:
        explicit implementation(const u32string &name)
        {
            KEYBOARD_LAYOUT_REQUIRE(!name.empty(), easyvrui::error_key_t::name_invalid);
            wstring mutex_name = MUTEX_NAME_PREFIX;

            for(char32_t character : name)
            {
                for(uint32_t shift = CHARACTER_BIT_COUNT;shift > 0u;)
                {
                    shift -= HEX_BIT_COUNT;
                    mutex_name += HEX_DIGIT[((static_cast<uint32_t>(character) >> shift) & HEX_MASK)];
                }
            }

            handle = CreateMutexW(nullptr, FALSE, mutex_name.c_str());
            const uint32_t STATUS = static_cast<uint32_t>(GetLastError());
            KEYBOARD_LAYOUT_REQUIRE(handle != nullptr, easyvrui::error_key_t::operation_failed);
            acquired = STATUS != static_cast<uint32_t>(ERROR_ALREADY_EXISTS);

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