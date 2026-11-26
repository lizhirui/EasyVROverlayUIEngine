#include "drive_management.h"
#include "volume_query.h"
#include <Windows.h>
#include <Shlwapi.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <system_error>
#include <vector>

using namespace std;

void drive_management::refresh_drive_volume(drive_entry_t &drive, stop_token stop)
{
    get_volume_query().refresh_volume(drive, stop);
}

volume_query &drive_management::get_volume_query()
{
    static volume_query pool(get_executable_directory() / L"easyvrui_volume_query.exe");
    return pool;
}

void drive_management::prepare_volume_worker(stop_token stop)
{
    get_volume_query().prepare_worker(stop);
}

void drive_management::invalidate_volume_cache()
{
    get_volume_query().invalidate_cache();
}

wstring drive_management::get_byte_count_text(uint64_t byte_count)
{
    static constexpr uint64_t UNIT_BASE = 1024u;
    static constexpr const wchar_t *UNIT_LIST[] = {L"B", L"KB", L"MB", L"GB", L"TB", L"PB", L"EB"};
    static constexpr size_t UNIT_COUNT = sizeof(UNIT_LIST) / sizeof(UNIT_LIST[0]);
    static constexpr size_t TEXT_LENGTH = 64u;
    uint64_t divisor = 1u;
    size_t unit_index = 0u;

    while(((unit_index + size_t{1u}) < UNIT_COUNT) && ((byte_count / divisor) >= UNIT_BASE))
    {
        divisor *= UNIT_BASE;
        unit_index++;
    }

    if(unit_index == 0u)
    {
        return to_wstring(byte_count) + L" B";
    }

    wchar_t buffer[TEXT_LENGTH]{};
    HRESULT result = StrFormatByteSizeEx(byte_count, SFBS_FLAGS_TRUNCATE_UNDISPLAYED_DECIMAL_DIGITS, buffer, static_cast<UINT>(TEXT_LENGTH));

    if(SUCCEEDED(result))
    {
        wstring formatted = buffer;

        if(formatted.ends_with(UNIT_LIST[unit_index]))
        {
            return formatted;
        }
    }

    return (to_wstring(byte_count / divisor) + L" ") + UNIT_LIST[unit_index];
}

vector<drive_entry_t> drive_management::get_drive_list()
{
    DWORD required = GetLogicalDriveStringsW(0u, nullptr);

    if(required == 0u)
    {
        throw system_error(static_cast<int>(GetLastError()), system_category(), "GetLogicalDriveStringsW");
    }

    vector<wchar_t> buffer(static_cast<size_t>(required), L'\0');

    while(true)
    {
        DWORD length = GetLogicalDriveStringsW(static_cast<DWORD>(buffer.size()), buffer.data());

        if(length == 0u)
        {
            throw system_error(static_cast<int>(GetLastError()), system_category(), "GetLogicalDriveStringsW");
        }

        if(static_cast<size_t>(length) < buffer.size())
        {
            break;
        }

        if(length == numeric_limits<DWORD>::max())
        {
            throw length_error("GetLogicalDriveStringsW exceeded its DWORD buffer size");
        }

        buffer.resize(static_cast<size_t>(length) + size_t{1u});
    }

    vector<drive_entry_t> drive_list;

    for(const wchar_t *current = buffer.data();*current != L'\0';current += wcslen(current) + 1u)
    {
        drive_entry_t entry;
        entry.path = filesystem::path(current);

        switch(GetDriveTypeW(current))
        {
            case DRIVE_FIXED:
            {
                entry.type = drive_type_t::local;
                break;
            }

            case DRIVE_REMOVABLE:
            {
                entry.type = drive_type_t::removable;
                break;
            }

            case DRIVE_REMOTE:
            {
                entry.type = drive_type_t::network;
                break;
            }

            case DRIVE_CDROM:
            {
                entry.type = drive_type_t::optical;
                break;
            }

            default:
            {
                entry.type = drive_type_t::generic;
                break;
            }
        }

        entry.volume_pending = true;
        drive_list.push_back(entry);
    }

    return drive_list;
}

filesystem::path drive_management::get_executable_directory()
{
    vector<wchar_t> buffer(static_cast<size_t>(MAX_PATH) + size_t{1u}, L'\0');
    size_t maximum_size = min(buffer.max_size(), static_cast<size_t>(numeric_limits<DWORD>::max()));

    while(true)
    {
        DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));

        if(length == 0u)
        {
            throw system_error(static_cast<int>(GetLastError()), system_category(), "GetModuleFileNameW");
        }

        if(static_cast<size_t>(length) < buffer.size())
        {
            return filesystem::path(wstring(buffer.data(), static_cast<size_t>(length))).parent_path();
        }

        if(buffer.size() >= maximum_size)
        {
            throw length_error("GetModuleFileNameW exceeded its DWORD buffer size");
        }

        size_t next_size = (buffer.size() > (maximum_size / size_t{2u})) ? maximum_size : (buffer.size() * size_t{2u});
        buffer.resize(next_size);
    }
}