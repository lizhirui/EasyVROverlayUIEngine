#include "process_launcher.h"
#include <Windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <xmllite.h>
#include <filesystem>
#include <memory>
#include <string_view>

using namespace std;
using Microsoft::WRL::ComPtr;

namespace easyvrui
{
    static bool get_executable_requires_administrator(const filesystem::path &path)
    {
        using module_ptr = unique_ptr<remove_pointer_t<HMODULE>, decltype(&FreeLibrary)>;
        module_ptr module(LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE), FreeLibrary);

        if(!module)
        {
            return false;
        }

        HRSRC resource = FindResourceW(module.get(), CREATEPROCESS_MANIFEST_RESOURCE_ID, RT_MANIFEST);
        HGLOBAL data = resource ? LoadResource(module.get(), resource) : nullptr;
        const auto *buffer = data ? static_cast<const uint8_t *>(LockResource(data)) : nullptr;

        if(!buffer)
        {
            return false;
        }

        ComPtr<IStream> stream;
        stream.Attach(SHCreateMemStream(buffer, SizeofResource(module.get(), resource)));
        ComPtr<IXmlReader> reader;

        if(!stream || FAILED(CreateXmlReader(IID_PPV_ARGS(reader.GetAddressOf()), nullptr)))
        {
            return false;
        }

        if(FAILED(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)) || FAILED(reader->SetInput(stream.Get())))
        {
            return false;
        }

        XmlNodeType type{};

        while(reader->Read(&type) == S_OK)
        {
            const wchar_t *name = nullptr;
            const wchar_t *space = nullptr;

            if(((type == XmlNodeType_Element) && SUCCEEDED(reader->GetLocalName(&name, nullptr))) && (name && (wstring_view(name) == L"requestedExecutionLevel")))
            {
                const wchar_t *value = nullptr;
                return (SUCCEEDED(reader->GetNamespaceUri(&space, nullptr)) && (space && (wstring_view(space) == L"urn:schemas-microsoft-com:asm.v3"))) && ((reader->MoveToAttributeByName(L"level", nullptr) == S_OK) && (SUCCEEDED(reader->GetValue(&value, nullptr)) && (value && (wstring_view(value) == L"requireAdministrator"))));
            }
        }

        return false;
    }

    static bool get_shortcut_requires_administrator(const filesystem::path &path)
    {
        static thread_local HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

        if(FAILED(status) && (status != RPC_E_CHANGED_MODE))
        {
            return false;
        }

        static thread_local unique_ptr<void, decltype([](void *)
        {
            CoUninitialize();
        })>

        apartment(SUCCEEDED(status) ? static_cast<void *>(&status) : nullptr);
        ComPtr<IShellLinkW> link;
        ComPtr<IPersistFile> file;
        ComPtr<IShellLinkDataList> data;

        if((FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(link.GetAddressOf()))) || FAILED(link.As(&file))) || FAILED(file->Load(path.c_str(), STGM_READ)))
        {
            return false;
        }

        DWORD flag = 0u;

        if((SUCCEEDED(link.As(&data)) && SUCCEEDED(data->GetFlags(&flag))) && ((flag & SLDF_RUNAS_USER) != 0u))
        {
            return true;
        }

        wchar_t target[MAX_PATH]{};
        return (link->GetPath(target, MAX_PATH, nullptr, SLGP_RAWPATH) == S_OK) && get_executable_requires_administrator(target);
    }

    bool get_path_requires_administrator(const filesystem::path &path)
    {
        auto extension = path.extension().wstring();

        if(CompareStringOrdinal(extension.c_str(), -1, L".lnk", -1, TRUE) == CSTR_EQUAL)
        {
            return get_shortcut_requires_administrator(path);
        }

        return (CompareStringOrdinal(extension.c_str(), -1, L".exe", -1, TRUE) == CSTR_EQUAL) && get_executable_requires_administrator(path);
    }
}