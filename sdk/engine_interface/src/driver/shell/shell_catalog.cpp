#include "shell_catalog.h"
#include "drawing_image.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include <Windows.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std;

namespace easyvr
{
    class shell_catalog::implementation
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
                        HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                        REQUIRE(SUCCEEDED(result) || (result == RPC_E_CHANGED_MODE), error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(result)));
                        initialized = SUCCEEDED(result);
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
                        REQUIRE(context != nullptr, error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(GetLastError())));
                        void *memory = nullptr;
                        bitmap = CreateDIBSection(context, &information, DIB_RGB_COLORS, &memory, nullptr, 0u);

                        if((bitmap == nullptr) || (memory == nullptr))
                        {
                            uint32_t error = static_cast<uint32_t>(GetLastError());

                            if(bitmap != nullptr)
                            {
                                DeleteObject(bitmap);
                            }

                            DeleteDC(context);
                            REQUIRE((bitmap != nullptr) && (memory != nullptr), error_key_t::invalid_drawing_image, to_string(error));
                        }

                        previous = SelectObject(context, bitmap);

                        if((previous == nullptr) || (previous == HGDI_ERROR))
                        {
                            uint32_t error = static_cast<uint32_t>(GetLastError());
                            DeleteObject(bitmap);
                            DeleteDC(context);
                            REQUIRE((previous != nullptr) && (previous != HGDI_ERROR), error_key_t::invalid_drawing_image, to_string(error));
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
            friend class shell_catalog;

            static shared_ptr<const drawing_image> convert_icon(HICON icon, uint32_t size)
            {
                bitmap_canvas black(size, 0u);
                bitmap_canvas white(size, 255u);
                bool drawn = black.draw_icon(icon, size) && white.draw_icon(icon, size);
                REQUIRE(drawn, error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(GetLastError())));
                BOOL flushed = GdiFlush();
                REQUIRE(flushed != FALSE, error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(GetLastError())));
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

            static HICON get_shell_icon(const filesystem::path &path, int32_t index, uint32_t icon_size, bool use_file_attribute, bool directory_hint)
            {
                int32_t image_list_size = (icon_size <= 16u) ? SHIL_SMALL : ((icon_size <= 32u) ? SHIL_LARGE : ((icon_size <= 48u) ? SHIL_EXTRALARGE : SHIL_JUMBO));
                IImageList *image_list = nullptr;
                HICON icon = nullptr;

                if(SUCCEEDED(SHGetImageList(image_list_size, __uuidof(IImageList), reinterpret_cast<void **>(&image_list))))
                {
                    image_list->GetIcon(index, ILD_NORMAL, &icon);
                    image_list->Release();
                }

                if(icon == nullptr)
                {
                    SHFILEINFOW information{};
                    uint32_t flags = SHGFI_ICON | (use_file_attribute ? SHGFI_USEFILEATTRIBUTES : 0u);

                    if(icon_size <= 16u)
                    {
                        flags |= SHGFI_SMALLICON;
                    }
                    else
                    {
                        flags |= SHGFI_LARGEICON;
                    }

                    if(SHGetFileInfoW(path.c_str(), directory_hint ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &information, sizeof(information), flags) != 0u)
                    {
                        icon = information.hIcon;
                    }
                }

                return icon;
            }

        public:
            void clear_item_cache()
            {
                lock_guard guard(cache_lock);
                item_cache.clear();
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

            shell_item_info_t get_item_info(const filesystem::path &path, uint32_t icon_size, bool directory_hint)
            {
                static constexpr uint32_t MAXIMUM_ICON_SIZE = 256u;
                REQUIRE((icon_size > 0u) && (icon_size <= MAXIMUM_ICON_SIZE), error_key_t::invalid_drawing_image);
                pair<filesystem::path, uint32_t> key{path, icon_size};
                {
                    lock_guard guard(cache_lock);
                    auto iterator = item_cache.find(key);

                    if(iterator != item_cache.end())
                    {
                        return iterator->second;
                    }
                }

                static thread_local com_context apartment;
                shell_item_info_t result;
                int32_t image_index = -1;
                result.display_name = path.filename().empty() ? path.wstring() : path.filename().wstring();
                SHFILEINFOW information{};
                bool drive = path.root_path() == path;
                uint32_t drive_type = static_cast<uint32_t>(GetDriveTypeW(path.root_path().c_str()));
                bool remote = path.native().starts_with(L"\\\\") || (drive_type == DRIVE_REMOTE);
                bool offline_drive = (drive && (drive_type != DRIVE_FIXED)) && (drive_type != DRIVE_RAMDISK);
                bool use_file_attribute = remote || offline_drive;
                directory_hint = directory_hint || drive;
                uint32_t flags = (SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_SYSICONINDEX) | (use_file_attribute ? SHGFI_USEFILEATTRIBUTES : 0u);

                if(!offline_drive && (SHGetFileInfoW(path.c_str(), directory_hint ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &information, sizeof(information), flags) != 0u))
                {
                    if(information.szDisplayName[0] != L'\0')
                    {
                        result.display_name = information.szDisplayName;
                    }

                    result.type_name = information.szTypeName;
                    image_index = information.iIcon;
                }

                IShellItem *item = nullptr;

                if(!use_file_attribute && SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item))))
                {
                    PWSTR display_name = nullptr;

                    if(SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &display_name)))
                    {
                        result.display_name = display_name;
                        CoTaskMemFree(display_name);
                    }

                    item->Release();
                }

                if((image_index < 0) && (path.root_path() == path))
                {
                    image_index = get_drive_image_index(path);
                }

                if(image_index >= 0)
                {
                    HICON icon = get_shell_icon(path, image_index, icon_size, use_file_attribute, directory_hint);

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

                if(!result.icon)
                {
                    SHSTOCKICONINFO stock{};
                    stock.cbSize = sizeof(SHSTOCKICONINFO);
                    SHSTOCKICONID identifier = drive ? SIID_DRIVEUNKNOWN : (directory_hint ? SIID_FOLDER : SIID_DOCNOASSOC);
                    uint32_t icon_flag = SHGSI_ICON | ((icon_size <= 16u) ? SHGSI_SMALLICON : SHGSI_LARGEICON);

                    if(SUCCEEDED(SHGetStockIconInfo(identifier, icon_flag, &stock)) && (stock.hIcon != nullptr))
                    {
                        try
                        {
                            result.icon = convert_icon(stock.hIcon, icon_size);
                        }
                        catch(...)
                        {
                            DestroyIcon(stock.hIcon);
                            throw;
                        }

                        DestroyIcon(stock.hIcon);
                    }
                }

                lock_guard guard(cache_lock);

                if(item_cache.size() >= MAXIMUM_CACHE_ENTRY_COUNT)
                {
                    item_cache.erase(item_cache.begin());
                }

                return item_cache.insert_or_assign(key, move(result)).first->second;
            }
    };

    shell_catalog::shell_catalog() : state(make_unique<implementation>())
    {
    }

    shell_catalog::~shell_catalog() = default;

    shell_item_info_t shell_catalog::get_item_info(const filesystem::path &path, uint32_t icon_size, bool directory_hint)
    {
        return state->get_item_info(path, icon_size, directory_hint);
    }

    optional<shell_item_info_t> shell_catalog::get_cached_item_info(const filesystem::path &path, uint32_t icon_size)
    {
        return state->get_cached_item_info(path, icon_size);
    }

    shell_visibility_t shell_catalog::get_visibility_setting() const
    {
        return state->get_visibility_setting();
    }

    bool shell_catalog::is_path_visible(const filesystem::path &path, const shell_visibility_t &setting) const
    {
        return state->is_path_visible(path, setting);
    }

    void shell_catalog::clear_item_cache()
    {
        state->clear_item_cache();
    }

    vector<filesystem::path> shell_catalog::get_place_path_list() const
    {
        vector<filesystem::path> result;

        for(const KNOWNFOLDERID &folder : {FOLDERID_Desktop, FOLDERID_Documents, FOLDERID_Downloads})
        {
            PWSTR path = nullptr;

            if(SUCCEEDED(SHGetKnownFolderPath(folder, KF_FLAG_DEFAULT, nullptr, &path)))
            {
                result.emplace_back(path);
                CoTaskMemFree(path);
            }
        }

        DWORD count = GetLogicalDriveStringsW(0u, nullptr);
        vector<wchar_t> buffer(static_cast<size_t>(count) + size_t{1u});
        DWORD written = GetLogicalDriveStringsW(static_cast<DWORD>(buffer.size()), buffer.data());

        if((written > 0u) && (written < static_cast<DWORD>(buffer.size())))
        {
            for(const wchar_t *path = buffer.data();*path != L'\0';path += wcslen(path) + size_t{1u})
            {
                result.emplace_back(path);
            }
        }

        return result;
    }

    bool shell_catalog::is_file_path_valid(const filesystem::path &path) const
    {
        if(path.empty())
        {
            return false;
        }

        for(const auto &part : path.relative_path())
        {
            wstring name = part.wstring();

            if((name.empty() || (name == L".")) || (name == L".."))
            {
                continue;
            }

            if((name.back() == L'.') || (name.back() == L' '))
            {
                return false;
            }

            for(wchar_t value : name)
            {
                if((value < L' ') || (wstring_view(L"<>:\"|?*").find(value) != wstring_view::npos))
                {
                    return false;
                }
            }

            name = name.substr(0u, name.find(L'.'));

            while(!name.empty() && (name.back() == L' '))
            {
                name.pop_back();
            }

            transform(name.begin(), name.end(), name.begin(), towupper);
            bool numbered_device = ((name.size() == 4u) && ((name.starts_with(L"COM")) || (name.starts_with(L"LPT")))) && (((((name[3u] >= L'1') && (name[3u] <= L'9')) || (name[3u] == L'\u00b9')) || (name[3u] == L'\u00b2')) || (name[3u] == L'\u00b3'));

            if(((((((name == L"CON") || (name == L"PRN")) || (name == L"AUX")) || (name == L"NUL")) || (name == L"CONIN$")) || (name == L"CONOUT$")) || numbered_device)
            {
                return false;
            }
        }

        return true;
    }

    wstring shell_catalog::get_modified_text(filesystem::file_time_type value) const
    {
        auto time = chrono::system_clock::to_time_t(chrono::system_clock::now() + (value - chrono::file_clock::now()));
        tm local{};

        if(localtime_s(&local, &time) != 0)
        {
            return {};
        }

        SYSTEMTIME system{};
        system.wYear = static_cast<WORD>(local.tm_year + 1900);
        system.wMonth = static_cast<WORD>(local.tm_mon + 1);
        system.wDay = static_cast<WORD>(local.tm_mday);
        system.wHour = static_cast<WORD>(local.tm_hour);
        system.wMinute = static_cast<WORD>(local.tm_min);
        static constexpr int32_t BUFFER_LENGTH = 128;
        wchar_t date_buffer[BUFFER_LENGTH]{};
        wchar_t time_buffer[BUFFER_LENGTH]{};

        if((GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &system, nullptr, date_buffer, BUFFER_LENGTH, nullptr) == 0) || (GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &system, nullptr, time_buffer, BUFFER_LENGTH) == 0))
        {
            return {};
        }

        return (wstring(date_buffer) + L" ") + time_buffer;
    }

    wstring shell_catalog::get_size_text(uintmax_t value) const
    {
        static constexpr uintmax_t KILOBYTE = 1024u;
        uintmax_t count = (value / KILOBYTE) + (((value % KILOBYTE) == 0u) ? uintmax_t{0u} : uintmax_t{1u});
        wstring text = to_wstring(count);
        static constexpr int32_t BUFFER_LENGTH = 128;
        wchar_t buffer[BUFFER_LENGTH]{};
        NUMBERFMTW format{};
        format.NumDigits = 0u;
        format.LeadingZero = 1u;
        format.Grouping = 3u;
        wchar_t decimal_buffer[BUFFER_LENGTH]{};
        wchar_t thousand_buffer[BUFFER_LENGTH]{};
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, decimal_buffer, BUFFER_LENGTH);
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, thousand_buffer, BUFFER_LENGTH);
        format.lpDecimalSep = decimal_buffer;
        format.lpThousandSep = thousand_buffer;

        if(GetNumberFormatEx(LOCALE_NAME_USER_DEFAULT, 0u, text.c_str(), &format, buffer, BUFFER_LENGTH) != 0)
        {
            text = buffer;
        }

        return text + L" KB";
    }

    bool shell_catalog::is_filename_match(const filesystem::path &value, const u32string &pattern) const
    {
        wstring filename = value.filename().wstring();
        wstring mask = convert_u32str_to_wstr(pattern);

        if((mask == L"*") || (mask == L"*.*"))
        {
            return true;
        }

        size_t filename_index = 0u;
        size_t mask_index = 0u;
        size_t star_index = wstring::npos;
        size_t retry_index = 0u;

        while(filename_index < filename.size())
        {
            if((mask_index < mask.size()) && ((mask[mask_index] == L'?') || (CompareStringOrdinal(filename.data() + filename_index, 1, mask.data() + mask_index, 1, TRUE) == CSTR_EQUAL)))
            {
                filename_index++;
                mask_index++;
            }
            else if((mask_index < mask.size()) && (mask[mask_index] == L'*'))
            {
                star_index = mask_index;
                mask_index++;
                retry_index = filename_index;
            }
            else if(star_index != wstring::npos)
            {
                mask_index = star_index + 1u;
                retry_index++;
                filename_index = retry_index;
            }
            else
            {
                return false;
            }
        }

        while((mask_index < mask.size()) && (mask[mask_index] == L'*'))
        {
            mask_index++;
        }

        return mask_index == mask.size();
    }

    shared_ptr<const drawing_image> shell_catalog::get_dialog_icon(shell_dialog_icon_t value, uint32_t size)
    {
        REQUIRE((size > 0u) && (size <= static_cast<uint32_t>(numeric_limits<int32_t>::max())), error_key_t::invalid_drawing_image);
        LPCWSTR resource = IDI_INFORMATION;

        switch(value)
        {
            case shell_dialog_icon_t::information:
            {
                resource = IDI_INFORMATION;
                break;
            }

            case shell_dialog_icon_t::warning:
            {
                resource = IDI_WARNING;
                break;
            }

            case shell_dialog_icon_t::error:
            {
                resource = IDI_ERROR;
                break;
            }

            case shell_dialog_icon_t::question:
            {
                resource = IDI_QUESTION;
                break;
            }

            default:
            {
                REQUIRE(false, error_key_t::candidate_index_invalid);
            }
        }

        HICON icon = static_cast<HICON>(LoadImageW(nullptr, resource, IMAGE_ICON, static_cast<int32_t>(size), static_cast<int32_t>(size), LR_SHARED));
        REQUIRE(icon != nullptr, error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(GetLastError())));
        return implementation::convert_icon(icon, size);
    }
}