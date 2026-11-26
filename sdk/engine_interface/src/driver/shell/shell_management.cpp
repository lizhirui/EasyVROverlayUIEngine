#include "shell_management.h"
#include "easyvrui/application_management.h"
#include "easyvrui/common/require.h"
#include "drawing_image.h"
#include "driver/image/image_decoder.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/text_encoding.h"
#include <Windows.h>
#include <Lm.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winnetwk.h>
#include <wrl/client.h>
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
#include <tuple>
#include <utility>
#include <vector>

using namespace std;

#pragma comment(lib, "Netapi32.lib")

namespace easyvrui
{
    class shell_management::implementation
    {
        private:
            static constexpr size_t MAXIMUM_CACHE_ENTRY_COUNT = 256u;
            static constexpr chrono::seconds CACHE_LIFETIME{60};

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
                    explicit bitmap_canvas(uint32_t size)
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
                    }

                    void clear_canvas(uint32_t size, uint8_t background)
                    {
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

            friend class shell_management;

            struct system_icon_entry_t
            {
                shared_ptr<drawing_image> image;
                chrono::steady_clock::time_point expires;
            };

            struct system_icon_cache_t
            {
                struct association_entry_t
                {
                    wstring type_name;
                    int32_t index = -1;
                    chrono::steady_clock::time_point expires;
                };

                mutex lock;
                map<tuple<int32_t, uint32_t, bool>, system_icon_entry_t> entry_map;
                map<pair<wstring, bool>, association_entry_t> association_map;
                uint64_t epoch = 0u;
            };

            static system_icon_cache_t &get_system_icon_cache()
            {
                static system_icon_cache_t cache;
                return cache;
            }

            static shared_ptr<drawing_image> convert_icon(HICON icon, uint32_t size)
            {
                static thread_local uint32_t canvas_size = 0u;
                static thread_local unique_ptr<bitmap_canvas> black;
                static thread_local unique_ptr<bitmap_canvas> white;

                if(canvas_size != size)
                {
                    auto next_black = make_unique<bitmap_canvas>(size);
                    auto next_white = make_unique<bitmap_canvas>(size);
                    black = move(next_black);
                    white = move(next_white);
                    canvas_size = size;
                }

                black->clear_canvas(size, 0u);
                white->clear_canvas(size, 255u);
                bool drawn = black->draw_icon(icon, size) && white->draw_icon(icon, size);
                REQUIRE(drawn, error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(GetLastError())));
                BOOL flushed = GdiFlush();
                REQUIRE(flushed != FALSE, error_key_t::invalid_drawing_image, to_string(static_cast<uint32_t>(GetLastError())));
                size_t pixel_count = static_cast<size_t>(size) * static_cast<size_t>(size);
                vector<uint8_t> pixel_data(pixel_count * size_t{4u});
                const uint8_t *black_pixel = black->get_pixel_data();
                const uint8_t *white_pixel = white->get_pixel_data();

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
                        return easyvrui::convert_wstr_to_u32str(buffer.data());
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
                        unique_ptr<void, decltype(&CoTaskMemFree)> identity(raw_identity, &CoTaskMemFree);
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
                    auto target = easyvrui::convert_u32str_to_wstr(result.network_target);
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

            static HICON get_image_list_icon(int32_t index, uint32_t icon_size)
            {
                static constexpr uint32_t IMAGE_INDEX_MASK = 0x00ffffffu;
                static constexpr uint32_t OVERLAY_INDEX_SHIFT = 24u;
                int32_t image_list_size = (icon_size <= 16u) ? SHIL_SMALL : ((icon_size <= 32u) ? SHIL_LARGE : ((icon_size <= 48u) ? SHIL_EXTRALARGE : SHIL_JUMBO));
                uint32_t packed_index = static_cast<uint32_t>(index);
                uint32_t overlay_index = packed_index >> OVERLAY_INDEX_SHIFT;
                IImageList *image_list = nullptr;
                HICON icon = nullptr;

                if(SUCCEEDED(SHGetImageList(image_list_size, __uuidof(IImageList), reinterpret_cast<void **>(&image_list))))
                {
                    image_list->GetIcon(static_cast<int32_t>(packed_index & IMAGE_INDEX_MASK), ILD_NORMAL | INDEXTOOVERLAYMASK(overlay_index), &icon);
                    image_list->Release();
                }

                return icon;
            }

        public:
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

            shell_item_info_t get_item_info(const filesystem::path &path, uint32_t icon_size, optional<bool> directory_hint)
            {
                static constexpr uint32_t MAXIMUM_ICON_SIZE = 256u;
                REQUIRE((icon_size > 0u) && (icon_size <= MAXIMUM_ICON_SIZE), error_key_t::invalid_drawing_image);
                media_error_scope error_mode;
                static thread_local com_context apartment;
                shell_item_info_t result;
                result.display_name = path.filename().empty() ? path.wstring() : path.filename().wstring();
                SHFILEINFOW information{};
                bool drive = path.root_path() == path;
                bool custom = get_has_individual_file_icon(path);
                bool remote = (((!directory_hint || (*directory_hint)) || drive) || custom) && shell_management::is_remote_icon_path(path);
                error_code error;
                bool directory = drive || (directory_hint ? (*directory_hint) : (!remote && filesystem::is_directory(path, error)));
                bool independent = (!directory && !remote) && custom;
                uint32_t flags = SHGFI_TYPENAME | SHGFI_USEFILEATTRIBUTES;
                flags |= independent ? 0u : SHGFI_SYSICONINDEX;

                if((directory && !drive) && !remote)
                {
                    DWORD attribute = GetFileAttributesW(path.c_str());

                    if((attribute != INVALID_FILE_ATTRIBUTES) && ((attribute & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_SYSTEM)) != 0u))
                    {
                        flags = (SHGFI_TYPENAME | SHGFI_SYSICONINDEX) | SHGFI_DISPLAYNAME;
                    }
                }

                if(drive)
                {
                    result.display_name.clear();
                    get_drive_item_info(path, result);

                    if(result.display_name.empty())
                    {
                        result.display_name = path.root_name().wstring();

                        if(!result.network_target.empty())
                        {
                            result.display_name += L" \u2014 " + convert_u32str_to_wstr(result.network_target);
                        }
                    }
                }
                else if(!independent && ((flags & SHGFI_USEFILEATTRIBUTES) != 0u))
                {
                    auto system = shell_management::load_system_file_info(path, directory, icon_size);
                    result.type_name = move(system.type_name);
                    result.icon = move(system.icon);
                }
                else if(SHGetFileInfoW(path.c_str(), directory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &information, sizeof(information), flags) != 0u)
                {
                    result.type_name = information.szTypeName;

                    if(information.szDisplayName[0] != L'\0')
                    {
                        result.display_name = information.szDisplayName;
                    }

                    if(!independent)
                    {
                        result.icon = shell_management::load_system_file_icon(information.iIcon, icon_size, false);
                    }
                }

                if(drive)
                {
                    result.icon = shell_management::load_file_icon(path, icon_size, true);
                }
                else if(independent)
                {
                    result.icon = easyvrui::get_file_icon(path, icon_size);
                }

                if(!result.icon && !drive)
                {
                    result.icon = easyvrui::get_default_file_icon(directory, drive, icon_size, independent && easyvrui::get_file_icon_badge(path));
                }

                return result;
            }
    };

    bool shell_management::is_server_root(const filesystem::path &path)
    {
        auto root = path.root_name().wstring();

        if(root.size() <= 2u)
        {
            return false;
        }

        return (((root[0u] == L'\\') || (root[0u] == L'/')) && ((root[1u] == L'\\') || (root[1u] == L'/'))) && (((root[2u] != L'?') && (root.substr(2u) != L".")) && path.relative_path().empty());
    }

    filesystem::path shell_management::get_absolute_navigation_path(const filesystem::path &path, error_code &error)
    {
        if(is_server_root(path))
        {
            error.clear();
            return path.root_name().make_preferred();
        }

        return filesystem::absolute(path, error).lexically_normal();
    }

    filesystem::path shell_management::get_disk_share_path(const filesystem::path &server, uint32_t type, wstring_view name)
    {
        if(((type & STYPE_MASK) != STYPE_DISKTREE) || ((name.empty() || name.ends_with(L'$')) || (name.find_first_of(L"/\\") != wstring_view::npos)))
        {
            return {};
        }

        auto result = server.root_name().make_preferred();
        result += L"\\";
        result += name;
        return result;
    }

    vector<filesystem::path> shell_management::get_server_share_list(const filesystem::path &path, const function<bool()> &canceled)
    {
        vector<filesystem::path> result;
        auto root = filesystem::path(path.root_name().make_preferred());
        auto server_name = root.wstring();
        DWORD resume = 0u;
        NET_API_STATUS status = NERR_Success;

        do
        {
            if(canceled && canceled())
            {
                return {};
            }

            LPBYTE buffer = nullptr;
            DWORD count = 0u;
            DWORD total = 0u;
            DWORD previous = resume;
            status = NetShareEnum(server_name.data(), 1u, &buffer, MAX_PREFERRED_LENGTH, &count, &total, &resume);
            unique_ptr<uint8_t, decltype(&NetApiBufferFree)> page(buffer, NetApiBufferFree);

            if((status != NERR_Success) && (status != ERROR_MORE_DATA))
            {
                throw system_error(static_cast<int32_t>(status), system_category(), "NetShareEnum");
            }

            auto item_list = reinterpret_cast<const SHARE_INFO_1 *>(page.get());

            for(DWORD index = 0u;index < count;index++)
            {
                const auto &item = item_list[index];
                wstring_view name = item.shi1_netname ? item.shi1_netname : L"";

                if(auto share = get_disk_share_path(root, item.shi1_type, name); !share.empty())
                {
                    result.push_back(move(share));
                }
            }

            if((status == ERROR_MORE_DATA) && (previous == resume))
            {
                throw system_error(static_cast<int32_t>(status), system_category(), "NetShareEnum");
            }
        }
        while(status == ERROR_MORE_DATA);
        return result;
    }

    shell_management::shell_management() : state(make_unique<implementation>())
    {
    }

    shell_management::~shell_management() = default;

    bool shell_management::is_remote_icon_path(const filesystem::path &path)
    {
        auto native = path.wstring();
        constexpr wstring_view EXTENDED_PREFIX = L"\\\\?\\";
        constexpr wstring_view UNC_PREFIX = L"\\\\?\\UNC\\";

        if(native.starts_with(EXTENDED_PREFIX))
        {
            int32_t length = static_cast<int32_t>(UNC_PREFIX.size());

            if((native.size() >= UNC_PREFIX.size()) && (CompareStringOrdinal(native.c_str(), length, UNC_PREFIX.data(), length, TRUE) == CSTR_EQUAL))
            {
                return true;
            }

            auto local = filesystem::path(native.substr(EXTENDED_PREFIX.size()));
            return local.has_root_name() && (GetDriveTypeW(local.root_path().c_str()) == DRIVE_REMOTE);
        }

        return native.starts_with(L"\\\\") || (GetDriveTypeW(path.root_path().c_str()) == DRIVE_REMOTE);
    }

    shared_ptr<drawing_image> shell_management::load_file_icon(const filesystem::path &path, uint32_t size, bool directory_hint)
    {
        implementation::media_error_scope error_mode;
        static thread_local implementation::com_context apartment;
        bool remote = is_remote_icon_path(path);
        bool drive = path.root_path() == path;
        error_code error;
        bool directory = (directory_hint || drive) || (!remote && filesystem::is_directory(path, error));
        SHFILEINFOW information{};
        uint32_t size_flag = (size <= 16u) ? SHGFI_SMALLICON : SHGFI_LARGEICON;

        if((!remote && !directory) && get_has_individual_file_icon(path))
        {
            if(SHGetFileInfoW(path.c_str(), 0u, &information, sizeof(information), SHGFI_ICON | size_flag) != 0u)
            {
                unique_ptr<remove_pointer_t<HICON>, decltype(&DestroyIcon)> icon(information.hIcon, DestroyIcon);

                if(icon)
                {
                    return implementation::convert_icon(icon.get(), size);
                }
            }
        }
        else if(drive)
        {
            uint32_t flag = ((SHGFI_ICON | SHGFI_SYSICONINDEX) | (SHGFI_ADDOVERLAYS | SHGFI_OVERLAYINDEX)) | size_flag;
            bool found = SHGetFileInfoW(path.c_str(), 0u, &information, sizeof(information), flag) != 0u;
            unique_ptr<remove_pointer_t<HICON>, decltype(&DestroyIcon)> raw(information.hIcon, DestroyIcon);
            int32_t index = found ? information.iIcon : implementation::get_drive_image_index(path);

            if(auto icon = load_system_file_icon(index, size, false))
            {
                return icon;
            }

            if(raw)
            {
                return implementation::convert_icon(raw.get(), size);
            }
        }
        else
        {
            if(auto icon = load_system_file_info(path, directory, size).icon)
            {
                return icon;
            }
        }

        return load_default_file_icon(directory, drive, size);
    }

    shared_ptr<drawing_image> shell_management::load_system_file_icon(int32_t index, uint32_t size, bool administrator_badge)
    {
        static constexpr uint32_t MAXIMUM_SIZE = 256u;
        REQUIRE((size > 0u) && (size <= MAXIMUM_SIZE), error_key_t::invalid_drawing_image);

        if(index < 0)
        {
            return {};
        }

        auto &cache = implementation::get_system_icon_cache();
        auto key = tuple{index, size, administrator_badge};
        lock_guard guard(cache.lock);
        auto now = chrono::steady_clock::now();

        if(auto found = cache.entry_map.find(key); found != cache.entry_map.end())
        {
            if(now < found->second.expires)
            {
                return found->second.image;
            }

            cache.entry_map.erase(found);
        }

        static thread_local implementation::com_context apartment;
        unique_ptr<remove_pointer_t<HICON>, decltype(&DestroyIcon)> raw(implementation::get_image_list_icon(index, size), DestroyIcon);

        if(!raw)
        {
            return {};
        }

        auto icon = implementation::convert_icon(raw.get(), size);

        if(administrator_badge)
        {
            icon = image_decoder::render_file_icon(*icon, size, true);
        }

        if(cache.entry_map.size() >= implementation::MAXIMUM_CACHE_ENTRY_COUNT)
        {
            cache.entry_map.erase(cache.entry_map.begin());
        }

        return cache.entry_map.emplace(key, implementation::system_icon_entry_t{move(icon), now + implementation::CACHE_LIFETIME}).first->second.image;
    }

    system_file_info_t shell_management::load_system_file_info(const filesystem::path &path, bool directory, uint32_t size)
    {
        auto extension = directory ? wstring{} : path.extension().wstring();

        ranges::transform(extension, extension.begin(), [](wchar_t value)
        {
            return static_cast<wchar_t>(towlower(value));
        });

        auto key = pair{move(extension), directory};
        auto &cache = implementation::get_system_icon_cache();
        implementation::system_icon_cache_t::association_entry_t entry;
        {
            lock_guard guard(cache.lock);
            auto now = chrono::steady_clock::now();
            auto found = cache.association_map.find(key);

            if((found == cache.association_map.end()) || (found->second.expires <= now))
            {
                static thread_local implementation::com_context apartment;
                SHFILEINFOW information{};
                uint32_t flags = (SHGFI_SYSICONINDEX | SHGFI_TYPENAME) | SHGFI_USEFILEATTRIBUTES;

                if(SHGetFileInfoW(path.c_str(), directory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &information, sizeof(information), flags) != 0u)
                {
                    entry.type_name = information.szTypeName;
                    entry.index = information.iIcon;
                }

                entry.expires = now + implementation::CACHE_LIFETIME;

                if(cache.association_map.size() >= implementation::MAXIMUM_CACHE_ENTRY_COUNT)
                {
                    cache.association_map.erase(cache.association_map.begin());
                }

                cache.association_map.insert_or_assign(move(key), entry);
            }
            else
            {
                entry = found->second;
            }
        }

        return {move(entry.type_name), load_system_file_icon(entry.index, size, false)};
    }

    void shell_management::refresh_system_icon_cache()
    {
        auto &cache = implementation::get_system_icon_cache();
        lock_guard guard(cache.lock);
        cache.epoch++;
        cache.entry_map.clear();
        cache.association_map.clear();
    }

    shared_ptr<drawing_image> shell_management::load_default_file_icon(bool directory, bool drive, uint32_t size)
    {
        SHSTOCKICONINFO stock{};
        stock.cbSize = sizeof(stock);
        SHSTOCKICONID identifier = drive ? SIID_DRIVEUNKNOWN : (directory ? SIID_FOLDER : SIID_DOCNOASSOC);
        uint32_t flag = SHGSI_ICON | ((size <= 16u) ? SHGSI_SMALLICON : SHGSI_LARGEICON);

        if(FAILED(SHGetStockIconInfo(identifier, flag, &stock)))
        {
            return {};
        }

        unique_ptr<remove_pointer_t<HICON>, decltype(&DestroyIcon)> icon(stock.hIcon, DestroyIcon);
        return icon ? implementation::convert_icon(icon.get(), size) : nullptr;
    }

    shell_item_info_t shell_management::get_item_info(const filesystem::path &path, uint32_t icon_size, optional<bool> directory_hint)
    {
        return state->get_item_info(path, icon_size, directory_hint);
    }

    shell_visibility_t shell_management::get_visibility_setting() const
    {
        return state->get_visibility_setting();
    }

    bool shell_management::is_path_visible(const filesystem::path &path, const shell_visibility_t &setting) const
    {
        return state->is_path_visible(path, setting);
    }

    vector<filesystem::path> shell_management::get_place_path_list() const
    {
        vector<filesystem::path> result;

        for(const KNOWNFOLDERID &folder : {FOLDERID_Desktop, FOLDERID_Documents, FOLDERID_Downloads})
        {
            PWSTR path = nullptr;
            HRESULT status = SHGetKnownFolderPath(folder, KF_FLAG_DEFAULT, nullptr, &path);
            unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path_owner(path, &CoTaskMemFree);

            if(SUCCEEDED(status) && path_owner)
            {
                result.emplace_back(path_owner.get());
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

    bool shell_management::is_file_path_valid(const filesystem::path &path) const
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

    wstring shell_management::get_modified_text(filesystem::file_time_type value) const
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

    wstring shell_management::get_size_text(uintmax_t value) const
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

    bool shell_management::is_filename_match(const filesystem::path &value, const u32string &pattern) const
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

    shared_ptr<const drawing_image> shell_management::get_dialog_icon(shell_dialog_icon_t value, uint32_t size)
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