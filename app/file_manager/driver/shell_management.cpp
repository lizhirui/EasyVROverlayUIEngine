#include "shell_management.h"
#include "../application_support.h"
#include <easyvrui.h>
#include <Windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winnetwk.h>
#include <algorithm>
#include <chrono>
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

        static constexpr chrono::seconds CACHE_LIFETIME{60};
        map<pair<filesystem::path, uint32_t>, pair<shell_item_info_t, chrono::steady_clock::time_point>> item_cache;
        mutex cache_lock;
        uint64_t cache_epoch = 0u;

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

    public:
        shared_ptr<const drawing_image> get_default_icon(bool directory, bool drive, uint32_t icon_size)
        {
            return easyvrui::get_default_file_icon(directory, drive, icon_size);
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
            return ((iterator == item_cache.end()) || (iterator->second.second <= chrono::steady_clock::now())) ? optional<shell_item_info_t>{} : iterator->second.first;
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

        shell_item_info_t get_item_info(const filesystem::path &path, uint32_t icon_size, bool directory)
        {
            pair<filesystem::path, uint32_t> key{path, icon_size};
            bool drive = path.root_path() == path;
            uint64_t epoch = 0u;
            {
                lock_guard guard(cache_lock);
                auto iterator = item_cache.find(key);

                if((iterator != item_cache.end()) && (iterator->second.second > chrono::steady_clock::now()))
                {
                    return iterator->second.first;
                }

                epoch = cache_epoch;
            }

            media_error_scope error_mode;
            static thread_local com_context apartment;
            shell_item_info_t result;
            bool independent = !directory && easyvrui::get_has_individual_file_icon(path);

            if(drive)
            {
                get_drive_item_info(path, result);
                result.icon = easyvrui::get_file_icon(path, icon_size);
            }
            else
            {
                result.display_name = path.filename().empty() ? path.wstring() : path.filename().wstring();
                SHFILEINFOW information{};
                uint32_t flags = (SHGFI_USEFILEATTRIBUTES | SHGFI_TYPENAME) | (independent ? 0u : SHGFI_SYSICONINDEX);

                if(directory)
                {
                    DWORD attribute = GetFileAttributesW(path.c_str());

                    if((attribute != INVALID_FILE_ATTRIBUTES) && ((attribute & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_SYSTEM)) != 0u))
                    {
                        flags = (SHGFI_TYPENAME | SHGFI_SYSICONINDEX) | SHGFI_DISPLAYNAME;
                    }
                }

                if(!independent && ((flags & SHGFI_USEFILEATTRIBUTES) != 0u))
                {
                    auto system = easyvrui::get_system_file_info(path, directory, icon_size);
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
                        result.icon = easyvrui::get_system_file_icon(information.iIcon, icon_size);
                    }
                }
            }

            if(independent)
            {
                result.icon = easyvrui::get_file_icon(path, icon_size);
            }

            if(!result.icon && !drive)
            {
                result.icon = easyvrui::get_default_file_icon(directory, drive, icon_size, independent && easyvrui::get_file_icon_badge(path));
            }

            lock_guard guard(cache_lock);

            if(independent || (epoch != cache_epoch))
            {
                return result;
            }

            if(item_cache.size() >= MAXIMUM_CACHE_ENTRY_COUNT)
            {
                item_cache.erase(item_cache.begin());
            }

            return item_cache.insert_or_assign(key, pair{move(result), chrono::steady_clock::now() + CACHE_LIFETIME}).first->second.first;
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

shell_item_info_t shell_management::get_item_info(const filesystem::path &path, uint32_t icon_size, bool directory)
{
    return state->get_item_info(path, icon_size, directory);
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