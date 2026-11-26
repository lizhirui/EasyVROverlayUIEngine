#include "messagebox.h"
#include <windows.h>
#include <cstdint>
#include <limits>
#include <string>

using namespace std;

void show_native_messagebox(const string &diagnostic)
{
    wstring message;

    if(diagnostic.size() <= static_cast<size_t>(numeric_limits<int32_t>::max()))
    {
        auto size = static_cast<int32_t>(diagnostic.size());
        int32_t length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, diagnostic.data(), size, nullptr, 0);

        if(length > 0)
        {
            message.resize(static_cast<size_t>(length));
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, diagnostic.data(), size, message.data(), length);
        }
    }

    if(message.empty())
    {
        message.assign(diagnostic.begin(), diagnostic.end());
    }

    MessageBoxW(nullptr, message.c_str(), L"EasyVRScreen", MB_OK | MB_ICONERROR);
}