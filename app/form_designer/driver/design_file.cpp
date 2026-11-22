#include "design_file.h"
#include "../designer_error.h"
#include <drawing_image.h>
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

using namespace std;

atomic<uint64_t> design_file::sequence{0u};

filesystem::path design_file::get_temporary_path(const filesystem::path &path)
{
    while(true)
    {
        filesystem::path temporary = path;
        temporary += ((L".move." + to_wstring(GetCurrentProcessId())) + L".") + to_wstring(sequence.fetch_add(1u));
        HANDLE handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0u, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

        if(handle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(handle);
            return temporary;
        }

        DWORD error = GetLastError();

        if((error != ERROR_FILE_EXISTS) && (error != ERROR_ALREADY_EXISTS))
        {
            throw designer_error(U"designer_io", "CreateFileW(temporary, CREATE_NEW) != INVALID_HANDLE_VALUE");
        }
    }
}

filesystem::path design_file::get_actual_path(const filesystem::path &path)
{
    auto target = filesystem::absolute(path).lexically_normal();

    if(!filesystem::exists(target))
    {
        return target;
    }

    WIN32_FIND_DATAW entry{};
    HANDLE handle = FindFirstFileW(target.c_str(), &entry);

    if(handle == INVALID_HANDLE_VALUE)
    {
        throw designer_error(U"designer_io", "FindFirstFileW(path) != INVALID_HANDLE_VALUE");
    }

    FindClose(handle);
    return target.parent_path() / entry.cFileName;
}

string design_file::read_text(const filesystem::path &path)
{
    uintmax_t size = filesystem::file_size(path);

    if(size > static_cast<uintmax_t>(numeric_limits<size_t>::max()))
    {
        throw designer_error(U"designer_file_size", "size <= numeric_limits<size_t>::max()");
    }

    ifstream source(path, ios::binary);
    source.exceptions(ios::badbit | ios::failbit);
    string result(static_cast<size_t>(size), '\0');
    size_t offset = 0u;

    while(offset < result.size())
    {
        size_t count = min(result.size() - offset, static_cast<size_t>(numeric_limits<streamsize>::max()));
        source.read(result.data() + offset, static_cast<streamsize>(count));
        offset += count;
    }

    if(source.peek() != char_traits<char>::eof())
    {
        throw designer_error(U"designer_io", "source.peek() == char_traits<char>::eof()");
    }

    return result;
}

bool design_file::write_text(const filesystem::path &path, const string &text, bool replace)
{
    return write_data(path, span<const uint8_t>(reinterpret_cast<const uint8_t *>(text.data()), text.size()), replace);
}

bool design_file::write_data(const filesystem::path &path, span<const uint8_t> data, bool replace)
{
    filesystem::path target = filesystem::absolute(path).lexically_normal();
    filesystem::path temporary = target;
    temporary += ((L".tmp." + to_wstring(GetCurrentProcessId())) + L".") + to_wstring(sequence.fetch_add(1u));
    HANDLE handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0u, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

    if(handle == INVALID_HANDLE_VALUE)
    {
        throw designer_error(U"designer_io", "handle != INVALID_HANDLE_VALUE");
    }

    try
    {
        size_t offset = 0u;

        while(offset < data.size())
        {
            DWORD count = static_cast<DWORD>(min(data.size() - offset, static_cast<size_t>(numeric_limits<DWORD>::max())));
            DWORD written = 0u;
            BOOL success = WriteFile(handle, data.data() + offset, count, &written, nullptr);

            if((success == FALSE) || (written == 0u))
            {
                throw designer_error(U"designer_io", "WriteFile(...) != FALSE");
            }

            offset += static_cast<size_t>(written);
        }

        if(FlushFileBuffers(handle) == FALSE)
        {
            throw designer_error(U"designer_io", "FlushFileBuffers(...) != FALSE");
        }

        CloseHandle(handle);
        handle = INVALID_HANDLE_VALUE;
        DWORD flag = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0u);

        if(MoveFileExW(temporary.c_str(), target.c_str(), flag) == FALSE)
        {
            DWORD error = GetLastError();
            error_code cleanup_error;
            filesystem::remove(temporary, cleanup_error);

            if(!replace && ((error == ERROR_ALREADY_EXISTS) || (error == ERROR_FILE_EXISTS)))
            {
                return false;
            }

            throw designer_error(U"designer_io", "MoveFileExW(...) != FALSE");
        }

        return true;
    }
    catch(...)
    {
        if(handle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(handle);
        }

        error_code error;
        filesystem::remove(temporary, error);
        throw;
    }
}

void design_file::move_text(const filesystem::path &source, const filesystem::path &target, const string &text)
{
    filesystem::path original = filesystem::absolute(source).lexically_normal();
    filesystem::path destination = filesystem::absolute(target).lexically_normal();

    if(!filesystem::is_regular_file(original))
    {
        throw designer_error(U"designer_io", "is_regular_file(source)");
    }

    bool same_parent = filesystem::equivalent(original.parent_path(), destination.parent_path());
    bool same_name = original.filename() == destination.filename();

    if(same_parent && same_name)
    {
        write_text(destination, text);
        return;
    }

    if(filesystem::exists(destination))
    {
        bool case_only = same_parent && (CompareStringOrdinal(original.filename().c_str(), -1, destination.filename().c_str(), -1, TRUE) == CSTR_EQUAL);

        if(!case_only || !filesystem::equivalent(original, destination))
        {
            throw designer_error(U"designer_io", "!exists(destination)");
        }
    }

    filesystem::path staging;
    filesystem::path backup;
    bool source_moved = false;
    bool published = false;

    try
    {
        staging = get_temporary_path(destination);
        write_text(staging, text);
        backup = get_temporary_path(original);

        if(MoveFileExW(original.c_str(), backup.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == FALSE)
        {
            throw designer_error(U"designer_io", "MoveFileExW(source, backup) != FALSE");
        }

        source_moved = true;

        if(MoveFileExW(staging.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH) == FALSE)
        {
            throw designer_error(U"designer_io", "MoveFileExW(staging, destination) != FALSE");
        }

        published = true;
        staging.clear();

        if(DeleteFileW(backup.c_str()) == FALSE)
        {
            throw designer_error(U"designer_io", "DeleteFileW(backup) != FALSE");
        }

        source_moved = false;
        backup.clear();
    }
    catch(...)
    {
        bool restored = true;

        if(published && (DeleteFileW(destination.c_str()) == FALSE))
        {
            restored = false;
        }

        if(source_moved)
        {
            if(restored && (MoveFileExW(backup.c_str(), original.c_str(), MOVEFILE_WRITE_THROUGH) != FALSE))
            {
                source_moved = false;
                backup.clear();
            }
            else
            {
                restored = false;
            }
        }

        error_code cleanup_error;

        if(!staging.empty())
        {
            filesystem::remove(staging, cleanup_error);
        }

        if(!source_moved && !backup.empty())
        {
            filesystem::remove(backup, cleanup_error);
        }

        if(!restored)
        {
            throw designer_error(U"designer_io", "restore_original_file(source, backup)");
        }

        throw;
    }
}

vector<uint8_t> design_file::encode_bitmap(const drawing_image &image)
{
    static constexpr size_t FILE_HEADER_SIZE = 14u;
    static constexpr size_t DIB_HEADER_SIZE = 124u;
    static constexpr size_t PIXEL_OFFSET = FILE_HEADER_SIZE + DIB_HEADER_SIZE;
    const auto &pixel = image.get_pixel_data();
    uint64_t width = image.get_width();
    uint64_t height = image.get_height();

    if(((width > static_cast<uint64_t>(numeric_limits<int32_t>::max())) || (height > static_cast<uint64_t>(numeric_limits<int32_t>::max()))) || (pixel.size() > (static_cast<size_t>(numeric_limits<uint32_t>::max()) - PIXEL_OFFSET)))
    {
        throw designer_error(U"designer_property_value", "image dimensions and data fit a bitmap file");
    }

    vector<uint8_t> bitmap(PIXEL_OFFSET + pixel.size(), 0u);

    auto put_u32 = [&bitmap](size_t offset, uint32_t value)
    {
        for(uint32_t byte = 0u;byte < 4u;byte++)
        {
            bitmap[offset + static_cast<size_t>(byte)] = static_cast<uint8_t>(value >> (byte * 8u));
        }
    };

    bitmap[0] = 'B';
    bitmap[1] = 'M';
    put_u32(2u, static_cast<uint32_t>(bitmap.size()));
    put_u32(10u, static_cast<uint32_t>(PIXEL_OFFSET));
    put_u32(14u, static_cast<uint32_t>(DIB_HEADER_SIZE));
    put_u32(18u, static_cast<uint32_t>(width));
    put_u32(22u, static_cast<uint32_t>(-static_cast<int32_t>(height)));
    bitmap[26] = 1u;
    bitmap[28] = 32u;
    put_u32(30u, 3u);
    put_u32(34u, static_cast<uint32_t>(pixel.size()));
    // BITMAPV5HEADER stores the component masks for color and alpha.
    put_u32(54u, 0x00ff0000u);
    put_u32(58u, 0x0000ff00u);
    put_u32(62u, 0x000000ffu);
    put_u32(66u, 0xff000000u);
    put_u32(70u, 0x73524742u);

    for(size_t index = 0u;index < pixel.size();index += 4u)
    {
        bitmap[PIXEL_OFFSET + index] = pixel[index + 2u];
        bitmap[(PIXEL_OFFSET + index) + 1u] = pixel[index + 1u];
        bitmap[(PIXEL_OFFSET + index) + 2u] = pixel[index];
        bitmap[(PIXEL_OFFSET + index) + 3u] = pixel[index + 3u];
    }

    return bitmap;
}