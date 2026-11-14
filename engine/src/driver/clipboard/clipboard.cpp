#include "clipboard.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <cstdint>
#include <span>

using namespace std;

class clipboard_access
{
    private:
        static constexpr wchar_t OWNER_WINDOW_CLASS[] = L"STATIC";
        static constexpr size_t TEXT_TERMINATOR_COUNT = 1u;
        HWND owner_window = nullptr;
        HGLOBAL memory = nullptr;
        void *memory_data = nullptr;
        bool opened = false;
        bool owns_memory = false;

        void unlock_memory() noexcept
        {
            if(memory_data != nullptr)
            {
                GlobalUnlock(memory);
                memory_data = nullptr;
            }
        }

    public:
        clipboard_access() = default;
        clipboard_access(const clipboard_access &) = delete;

        ~clipboard_access()
        {
            unlock_memory();

            if(opened)
            {
                CloseClipboard();
            }

            if(owns_memory && (memory != nullptr))
            {
                GlobalFree(memory);
            }

            if(owner_window != nullptr)
            {
                DestroyWindow(owner_window);
            }
        }

        clipboard_access &operator=(const clipboard_access &) = delete;

        optional<u32string> read_text()
        {
            opened = OpenClipboard(nullptr) != FALSE;

            if(!opened)
            {
                return {};
            }

            memory = GetClipboardData(CF_UNICODETEXT);

            if(memory == nullptr)
            {
                return {};
            }

            size_t character_count = GlobalSize(memory) / sizeof(wchar_t);

            if(character_count == 0u)
            {
                return {};
            }

            memory_data = GlobalLock(memory);

            if(memory_data == nullptr)
            {
                return {};
            }

            auto data = static_cast<const wchar_t *>(memory_data);
            auto limit = data + character_count;
            auto end = find(data, limit, L'\0');

            if(end == limit)
            {
                return {};
            }

            try
            {
                return convert_wstr_to_u32str(wstring(data, end));
            }
            catch(const engine_error &)
            {
                return {};
            }
        }

        bool write_image(span<const uint8_t> dib_data)
        {
            if(dib_data.size() < sizeof(BITMAPV5HEADER))
            {
                return false;
            }

            BITMAPV5HEADER header{};
            memcpy(&header, dib_data.data(), sizeof(header));

            if((((header.bV5Size != sizeof(header)) || ((header.bV5Width <= 0) || (header.bV5Height >= 0))) || ((header.bV5Planes != 1u) || (header.bV5BitCount != 32u))) || (header.bV5Compression != BI_BITFIELDS))
            {
                return false;
            }

            constexpr uint64_t PIXEL_BYTE_COUNT = 4u;
            uint64_t byte_count = (static_cast<uint64_t>(header.bV5Width) * static_cast<uint64_t>(-static_cast<int64_t>(header.bV5Height))) * PIXEL_BYTE_COUNT;

            if((byte_count != static_cast<uint64_t>(dib_data.size() - sizeof(header))) || (byte_count != static_cast<uint64_t>(header.bV5SizeImage)))
            {
                return false;
            }

            owner_window = CreateWindowExW(0u, OWNER_WINDOW_CLASS, nullptr, 0u, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);

            if(owner_window == nullptr)
            {
                return false;
            }

            opened = OpenClipboard(owner_window) != FALSE;

            if(!opened)
            {
                return false;
            }

            memory = GlobalAlloc(GMEM_MOVEABLE, dib_data.size());

            if(memory == nullptr)
            {
                return false;
            }

            owns_memory = true;
            memory_data = GlobalLock(memory);

            if(memory_data == nullptr)
            {
                return false;
            }

            memcpy(memory_data, dib_data.data(), dib_data.size());
            unlock_memory();

            if(EmptyClipboard() == FALSE)
            {
                return false;
            }

            if(SetClipboardData(CF_DIBV5, memory) == nullptr)
            {
                return false;
            }

            owns_memory = false;
            memory = nullptr;
            return true;
        }

        bool write_text(const u32string &text)
        {
            if(text.find(U'\0') != u32string::npos)
            {
                return false;
            }

            auto content = convert_u32str_to_wstr(text);

            if(content.size() > ((numeric_limits<size_t>::max() / sizeof(wchar_t)) - TEXT_TERMINATOR_COUNT))
            {
                return false;
            }

            size_t byte_count = (content.size() + TEXT_TERMINATOR_COUNT) * sizeof(wchar_t);
            memory = GlobalAlloc(GMEM_MOVEABLE, byte_count);

            if(memory == nullptr)
            {
                return false;
            }

            owns_memory = true;
            memory_data = GlobalLock(memory);

            if(memory_data == nullptr)
            {
                return false;
            }

            memcpy(memory_data, content.c_str(), byte_count);
            unlock_memory();
            owner_window = CreateWindowExW(0u, OWNER_WINDOW_CLASS, nullptr, 0u, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);

            if(owner_window == nullptr)
            {
                return false;
            }

            opened = OpenClipboard(owner_window) != FALSE;

            if(!opened)
            {
                return false;
            }

            if(EmptyClipboard() == FALSE)
            {
                return false;
            }

            if(SetClipboardData(CF_UNICODETEXT, memory) == nullptr)
            {
                return false;
            }

            owns_memory = false;
            memory = nullptr;
            return true;
        }
};

optional<u32string> read_clipboard()
{
    clipboard_access access;
    return access.read_text();
}

bool write_clipboard(const u32string &text)
{
    clipboard_access access;
    return access.write_text(text);
}

bool write_clipboard_image(span<const uint8_t> dib_data)
{
    clipboard_access access;
    return access.write_image(dib_data);
}