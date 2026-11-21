#include "shell_management.h"
#include "../application_support.h"
#include <easyvrui.h>
#include <Windows.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winnetwk.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

class shell_management::implementation
{
    private:
        static constexpr size_t MAXIMUM_CACHE_ENTRY_COUNT = 256u;

        class com_context
        {
            private:
                bool initialized = false;

            public:
                com_context()
                {
                    initialized = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
                }

                ~com_context()
                {
                    if(initialized)
                    {
                        CoUninitialize();
                    }
                }
        };

        class bitmap_canvas
        {
            private:
                HDC context = nullptr;
                HBITMAP bitmap = nullptr;
                HGDIOBJ previous = nullptr;
                uint8_t *pixel_data = nullptr;

            public:
                bitmap_canvas(uint32_t size, uint8_t background)
                {
                    BITMAPINFO information{};
                    information.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    information.bmiHeader.biWidth = static_cast<LONG>(size);
                    information.bmiHeader.biHeight = -static_cast<LONG>(size);
                    information.bmiHeader.biPlanes = 1u;
                    information.bmiHeader.biBitCount = 32u;
                    information.bmiHeader.biCompression = BI_RGB;
                    context = CreateCompatibleDC(nullptr);

                    if(context == nullptr)
                    {
                        throw runtime_error("CreateCompatibleDC failed");
                    }

                    void *memory = nullptr;
                    bitmap = CreateDIBSection(context, &information, DIB_RGB_COLORS, &memory, nullptr, 0u);

                    if((bitmap == nullptr) || (memory == nullptr))
                    {
                        DeleteDC(context);
                        throw runtime_error("CreateDIBSection failed");
                    }

                    previous = SelectObject(context, bitmap);

                    if((previous == nullptr) || (previous == HGDI_ERROR))
                    {
                        DeleteObject(bitmap);
                        DeleteDC(context);
                        throw runtime_error("SelectObject failed");
                    }

                    pixel_data = static_cast<uint8_t *>(memory);
                    fill_n(pixel_data, (static_cast<size_t>(size) * static_cast<size_t>(size)) * size_t{4u}, background);
                }

                ~bitmap_canvas()
                {
                    SelectObject(context, previous);
                    DeleteObject(bitmap);
                    DeleteDC(context);
                }

                bool draw_icon(HICON icon, uint32_t size) const
                {
                    return DrawIconEx(context, 0, 0, icon, static_cast<int>(size), static_cast<int>(size), 0u, nullptr, DI_NORMAL) != FALSE;
                }

                const uint8_t *get_pixel_data() const
                {
                    return pixel_data;
                }
        };

        map<pair<filesystem::path, uint32_t>, shell_item_info_t> item_cache;
        mutex cache_lock;
        uint64_t cache_epoch = 0u;

        static shared_ptr<const drawing_image> convert_icon(HICON icon, uint32_t size)
        {
            bitmap_canvas black(size, 0u);
            bitmap_canvas white(size, 255u);

            if(!black.draw_icon(icon, size) || !white.draw_icon(icon, size))
            {
                throw runtime_error("DrawIconEx failed");
            }

            size_t pixel_count = static_cast<size_t>(size) * static_cast<size_t>(size);
            vector<uint8_t> pixel_data(pixel_count * size_t{4u});
            const uint8_t *black_pixel = black.get_pixel_data();
            const uint8_t *white_pixel = white.get_pixel_data();

            for(size_t index = 0u;index < pixel_count;index++)
            {
                size_t offset = index * size_t{4u};
                int32_t blue_difference = static_cast<int32_t>(white_pixel[offset]) - static_cast<int32_t>(black_pixel[offset]);
                int32_t green_difference = static_cast<int32_t>(white_pixel[(offset + size_t{1u})]) - static_cast<int32_t>(black_pixel[(offset + size_t{1u})]);
                int32_t red_difference = static_cast<int32_t>(white_pixel[(offset + size_t{2u})]) - static_cast<int32_t>(black_pixel[(offset + size_t{2u})]);
                int32_t average_difference = ((blue_difference + green_difference) + red_difference) / int32_t{3};
                uint32_t alpha = static_cast<uint32_t>(int32_t{255} - clamp(average_difference, int32_t{0}, int32_t{255}));

                for(size_t channel = 0u;channel < size_t{3u};channel++)
                {
                    size_t source_channel = size_t{2u} - channel;
                    uint32_t value = (alpha == 0u) ? 0u : (((static_cast<uint32_t>(black_pixel[(offset + source_channel)]) * 255u) + (alpha / 2u)) / alpha);
                    pixel_data[offset + channel] = static_cast<uint8_t>(min(value, uint32_t{255u}));
                }

                pixel_data[offset + size_t{3u}] = static_cast<uint8_t>(alpha);
            }

            return make_shared<drawing_image>(size, size, move(pixel_data));
        }

        class media_error_scope
        {
            private:
                DWORD previous = 0u;
                bool changed = false;

            public:
                media_error_scope()
                {
                    changed = SetThreadErrorMode(GetThreadErrorMode() | (SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX), &previous) != FALSE;
                }

                ~media_error_scope()
                {
                    if(changed)
                    {
                        SetThreadErrorMode(previous, nullptr);
                    }
                }
        };

        static u32string get_network_target(const filesystem::path &path)
        {
            auto device = path.root_name().wstring();

            if((device.size() != 2u) || (device[1u] != L':'))
            {
                return {};
            }

            static constexpr DWORD MAXIMUM_NETWORK_NAME_LENGTH = 32768u;
            vector<wchar_t> buffer(static_cast<size_t>(MAX_PATH) + size_t{1u}, L'\0');

            while(true)
            {
                DWORD length = static_cast<DWORD>(buffer.size());
                DWORD status = WNetGetConnectionW(device.c_str(), buffer.data(), &length);

                if(status == NO_ERROR)
                {
                    return file_manager_support::convert_wstr_to_u32str(buffer.data());
                }

                if((status != ERROR_MORE_DATA) || ((static_cast<size_t>(length) <= buffer.size()) || (length > MAXIMUM_NETWORK_NAME_LENGTH)))
                {
                    return {};
                }

                buffer.resize(static_cast<size_t>(length), L'\0');
            }
        }

        static int32_t get_drive_item_info(const filesystem::path &path, shell_item_info_t &result)
        {
            media_error_scope mode;
            result.network_target = get_network_target(path);
            IShellItem *raw_item = nullptr;
            PIDLIST_ABSOLUTE raw_identity = nullptr;
            SHFILEINFOW information{};
            static constexpr UINT FLAG = SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_SYSICONINDEX;
            bool found = false;

            if(SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&raw_item))))
            {
                auto release_item = [](IShellItem *item)
                {
                    item->Release();
                };

                unique_ptr<IShellItem, decltype(release_item)> item(raw_item, release_item);
                PWSTR raw_name = nullptr;
                HRESULT status = item->GetDisplayName(SIGDN_NORMALDISPLAY, &raw_name);
                unique_ptr<wchar_t, decltype(&CoTaskMemFree)> name(raw_name, &CoTaskMemFree);

                if(SUCCEEDED(status) && name)
                {
                    result.display_name = name.get();
                }

                if(SUCCEEDED(SHGetIDListFromObject(item.get(), &raw_identity)))
                {
                    unique_ptr<ITEMIDLIST, decltype(&CoTaskMemFree)> identity(raw_identity, &CoTaskMemFree);
                    found = SHGetFileInfoW(reinterpret_cast<LPCWSTR>(identity.get()), 0u, &information, sizeof(information), FLAG | SHGFI_PIDL) != 0u;
                }
            }

            if(!found)
            {
                found = SHGetFileInfoW(path.c_str(), 0u, &information, sizeof(information), FLAG) != 0u;
            }

            if(found)
            {
                if(result.display_name.empty() && (information.szDisplayName[0] != L'\0'))
                {
                    result.display_name = information.szDisplayName;
                }

                result.type_name = information.szTypeName;
            }

            if(!result.network_target.empty() && !result.display_name.empty())
            {
                auto target = file_manager_support::convert_u32str_to_wstr(result.network_target);
                auto separator = target.find(L'\\', 2u);
                auto server = target.substr(0u, separator);
                bool present = false;

                for(size_t offset = 0u;(offset + server.size()) <= result.display_name.size();offset++)
                {
                    if(CompareStringOrdinal(result.display_name.data() + offset, static_cast<int>(server.size()), server.data(), static_cast<int>(server.size()), TRUE) == CSTR_EQUAL)
                    {
                        present = true;
                        break;
                    }
                }

                if(!server.empty() && !present)
                {
                    result.display_name += L" \u2014 " + target;
                }
            }

            return found ? information.iIcon : -1;
        }

        static int32_t get_drive_image_index(const filesystem::path &path)
        {
            SHSTOCKICONID stock_icon_id = SIID_DRIVEUNKNOWN;

            switch(GetDriveTypeW(path.c_str()))
            {
                case DRIVE_FIXED:
                {
                    stock_icon_id = SIID_DRIVEFIXED;
                    break;
                }

                case DRIVE_REMOVABLE:
                {
                    stock_icon_id = SIID_DRIVEREMOVE;
                    break;
                }

                case DRIVE_CDROM:
                {
                    stock_icon_id = SIID_DRIVECD;
                    break;
                }

                case DRIVE_REMOTE:
                {
                    stock_icon_id = SIID_DRIVENET;
                    break;
                }

                case DRIVE_RAMDISK:
                {
                    stock_icon_id = SIID_DRIVERAM;
                    break;
                }

                default:
                {
                    break;
                }
            }

            SHSTOCKICONINFO stock{};
            stock.cbSize = sizeof(SHSTOCKICONINFO);

            if(FAILED(SHGetStockIconInfo(stock_icon_id, SHGSI_SYSICONINDEX, &stock)))
            {
                return -1;
            }

            return stock.iSysImageIndex;
        }

        static HICON get_shell_icon(const filesystem::path &path, int32_t index, uint32_t icon_size)
        {
            static constexpr uint32_t IMAGE_INDEX_MASK = 0x00ffffffu;
            static constexpr uint32_t OVERLAY_INDEX_SHIFT = 24u;
            int32_t image_list_size = (icon_size <= 16u) ? SHIL_SMALL : ((icon_size <= 32u) ? SHIL_LARGE : ((icon_size <= 48u) ? SHIL_EXTRALARGE : SHIL_JUMBO));
            SHFILEINFOW information{};
            uint32_t flag = SHGFI_ICON | SHGFI_SYSICONINDEX;
            flag |= (icon_size <= 16u) ? SHGFI_SMALLICON : SHGFI_LARGEICON;
            flag |= SHGFI_ADDOVERLAYS | SHGFI_OVERLAYINDEX;
            bool found = SHGetFileInfoW(path.c_str(), 0u, &information, sizeof(information), flag) != 0u;
            uint32_t packed_index = static_cast<uint32_t>(found ? information.iIcon : index);
            uint32_t overlay_index = packed_index >> OVERLAY_INDEX_SHIFT;
            IImageList *image_list = nullptr;
            HICON icon = nullptr;

            if(SUCCEEDED(SHGetImageList(image_list_size, __uuidof(IImageList), reinterpret_cast<void **>(&image_list))))
            {
                image_list->GetIcon(static_cast<int32_t>(packed_index & IMAGE_INDEX_MASK), ILD_NORMAL | INDEXTOOVERLAYMASK(overlay_index), &icon);
                image_list->Release();
            }

            if(icon == nullptr)
            {
                return information.hIcon;
            }

            if(information.hIcon != nullptr)
            {
                DestroyIcon(information.hIcon);
            }

            return icon;
        }

    public:
        shared_ptr<const drawing_image> get_default_icon(bool directory, bool drive, uint32_t icon_size)
        {
            com_context apartment;
            SHSTOCKICONINFO information{};
            information.cbSize = sizeof(information);
            SHSTOCKICONID type = drive ? SIID_DRIVEUNKNOWN : (directory ? SIID_FOLDER : SIID_DOCNOASSOC);
            uint32_t flag = SHGSI_ICON | ((icon_size <= 16u) ? SHGSI_SMALLICON : SHGSI_LARGEICON);

            if(FAILED(SHGetStockIconInfo(type, flag, &information)) || (information.hIcon == nullptr))
            {
                return {};
            }

            auto destroy_icon = [](HICON icon)
            {
                DestroyIcon(icon);
            };

            unique_ptr<HICON__, decltype(destroy_icon)> icon(information.hIcon, destroy_icon);
            return convert_icon(icon.get(), icon_size);
        }

        void clear_item_cache()
        {
            lock_guard guard(cache_lock);
            item_cache.clear();
            cache_epoch++;
        }

        optional<shell_item_info_t> get_cached_item_info(const filesystem::path &path, uint32_t icon_size)
        {
            lock_guard guard(cache_lock);
            auto iterator = item_cache.find({path, icon_size});
            return (iterator == item_cache.end()) ? optional<shell_item_info_t>{} : iterator->second;
        }

        shell_visibility_t get_visibility_setting() const
        {
            SHELLFLAGSTATE setting_state{};
            SHGetSettings(&setting_state, SSF_SHOWALLOBJECTS | SSF_SHOWSYSFILES);
            return shell_visibility_t{setting_state.fShowAllObjects != 0u, setting_state.fShowSysFiles != 0u};
        }

        bool is_path_visible(const filesystem::path &path, const shell_visibility_t &setting) const
        {
            DWORD attribute = GetFileAttributesW(path.c_str());

            if(attribute == INVALID_FILE_ATTRIBUTES)
            {
                return true;
            }

            return (((attribute & FILE_ATTRIBUTE_HIDDEN) == 0u) || setting.show_hidden) && (((attribute & FILE_ATTRIBUTE_SYSTEM) == 0u) || setting.show_system);
        }

        shell_item_info_t get_item_info(const filesystem::path &path, uint32_t icon_size)
        {
            pair<filesystem::path, uint32_t> key{path, icon_size};
            uint64_t epoch = 0u;
            {
                lock_guard guard(cache_lock);
                auto iterator = item_cache.find(key);

                if(iterator != item_cache.end())
                {
                    return iterator->second;
                }

                epoch = cache_epoch;
            }

            media_error_scope error_mode;
            com_context apartment;
            shell_item_info_t result;
            int32_t image_index = -1;

            if(path.root_path() == path)
            {
                image_index = get_drive_item_info(path, result);

                if(image_index < 0)
                {
                    image_index = get_drive_image_index(path);
                }
            }
            else
            {
                result.display_name = path.filename().empty() ? path.wstring() : path.filename().wstring();
                SHFILEINFOW information{};
                uint32_t flags = SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_SYSICONINDEX;

                if(SHGetFileInfoW(path.c_str(), 0u, &information, sizeof(information), flags) != 0u)
                {
                    if(information.szDisplayName[0] != L'\0')
                    {
                        result.display_name = information.szDisplayName;
                    }

                    result.type_name = information.szTypeName;
                    image_index = information.iIcon;
                }
            }

            if(image_index >= 0)
            {
                HICON icon = get_shell_icon(path, image_index, icon_size);

                if(icon != nullptr)
                {
                    try
                    {
                        result.icon = convert_icon(icon, icon_size);
                    }
                    catch(...)
                    {
                        DestroyIcon(icon);
                        throw;
                    }

                    DestroyIcon(icon);
                }
            }

            lock_guard guard(cache_lock);

            if(epoch != cache_epoch)
            {
                return result;
            }

            if(item_cache.size() >= MAXIMUM_CACHE_ENTRY_COUNT)
            {
                item_cache.erase(item_cache.begin());
            }

            return item_cache.insert_or_assign(key, move(result)).first->second;
        }
};

shell_management::shell_management() : state(make_unique<implementation>())
{
}

shell_management::~shell_management() = default;

void shell_management::clear_item_cache()
{
    state->clear_item_cache();
}

shared_ptr<const drawing_image> shell_management::get_default_icon(bool directory, bool drive, uint32_t icon_size)
{
    return state->get_default_icon(directory, drive, icon_size);
}

shell_item_info_t shell_management::get_item_info(const filesystem::path &path, uint32_t icon_size)
{
    return state->get_item_info(path, icon_size);
}

optional<shell_item_info_t> shell_management::get_cached_item_info(const filesystem::path &path, uint32_t icon_size)
{
    return state->get_cached_item_info(path, icon_size);
}

shell_visibility_t shell_management::get_visibility_setting() const
{
    return state->get_visibility_setting();
}

bool shell_management::is_path_visible(const filesystem::path &path, const shell_visibility_t &setting) const
{
    return state->is_path_visible(path, setting);
}