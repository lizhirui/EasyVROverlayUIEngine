#include "clipboard.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <cstdint>
#include <span>
#include <type_traits>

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
        using image_memory = unique_ptr<remove_pointer_t<HGLOBAL>, decltype(&GlobalFree)>;

        static image_memory allocate_image(span<const uint8_t> data)
        {
            image_memory allocation(data.empty() ? nullptr : GlobalAlloc(GMEM_MOVEABLE, data.size()), &GlobalFree);

            if(allocation)
            {
                auto destination = GlobalLock(allocation.get());

                if(destination == nullptr)
                {
                    allocation.reset();
                }
                else
                {
                    memcpy(destination, data.data(), data.size());
                    GlobalUnlock(allocation.get());
                }
            }

            return allocation;
        }

        static bool publish_image(uint32_t format, image_memory &allocation)
        {
            if((format == 0u) || (!allocation || (SetClipboardData(format, allocation.get()) == nullptr)))
            {
                return false;
            }

            allocation.release();
            return true;
        }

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

        bool write_image(const clipboard_image_data_t &image)
        {
            const auto &dib_data = image.dib_v5;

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

            auto dib_v5 = allocate_image(dib_data);
            auto dib = allocate_image(image.dib);
            auto png = allocate_image(image.png);

            if(!dib_v5 || (!image.dib.empty() && !dib))
            {
                return false;
            }

            if(EmptyClipboard() == FALSE)
            {
                return false;
            }

            bool written_png = png && publish_image(RegisterClipboardFormatW(L"PNG"), png);
            bool written_v5 = publish_image(CF_DIBV5, dib_v5);
            bool written_dib = publish_image(CF_DIB, dib);
            return (written_png || written_v5) || written_dib;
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

bool write_clipboard_image(const clipboard_image_data_t &image)
{
    clipboard_access access;
    return access.write_image(image);
}