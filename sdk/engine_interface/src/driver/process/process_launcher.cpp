#include "process_launcher.h"
#include "easyvrui/common/require.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <ole2.h>
#include <oleauto.h>
#include <servprov.h>
#include <exdisp.h>
#include <shellapi.h>
#include <shldisp.h>
#include <shlguid.h>
#include <shlobj.h>
#include <userenv.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace easyvrui
{
    using handle_ptr = unique_ptr<void, decltype([](HANDLE value)
    {
        CloseHandle(value);
    })>;

    static handle_ptr get_process_token(HANDLE process)
    {
        HANDLE value = nullptr;
        REQUIRE(OpenProcessToken(process, TOKEN_QUERY | TOKEN_DUPLICATE, &value) != FALSE, error_key_t::operation_failed);
        return handle_ptr(value);
    }

    static DWORD get_token_integrity(HANDLE token)
    {
        DWORD extent = 0u;
        GetTokenInformation(token, TokenIntegrityLevel, nullptr, 0u, &extent);
        REQUIRE(extent >= sizeof(TOKEN_MANDATORY_LABEL), error_key_t::operation_failed);
        vector<uint8_t> storage(extent);
        REQUIRE(GetTokenInformation(token, TokenIntegrityLevel, storage.data(), extent, &extent) != FALSE, error_key_t::operation_failed);
        auto sid = reinterpret_cast<const TOKEN_MANDATORY_LABEL *>(storage.data())->Label.Sid;
        return *GetSidSubAuthority(sid, static_cast<DWORD>(*GetSidSubAuthorityCount(sid)) - 1u);
    }

    static handle_ptr get_shell_token()
    {
        HWND shell = GetShellWindow();
        DWORD process_id = 0u;
        REQUIRE(shell && (GetWindowThreadProcessId(shell, &process_id) != 0u), error_key_t::operation_failed);
        handle_ptr process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id));
        REQUIRE(static_cast<bool>(process), error_key_t::operation_failed);
        auto token = get_process_token(process.get());
        auto integrity = get_token_integrity(token.get());
        REQUIRE(integrity == SECURITY_MANDATORY_MEDIUM_RID, error_key_t::operation_failed);
        return token;
    }

    static handle_ptr duplicate_primary_token(HANDLE source)
    {
        static constexpr DWORD PRIMARY_TOKEN_ACCESS = (((TOKEN_ASSIGN_PRIMARY | TOKEN_DUPLICATE) | TOKEN_QUERY) | TOKEN_ADJUST_DEFAULT) | TOKEN_ADJUST_SESSIONID;
        HANDLE primary = nullptr;

        if(DuplicateTokenEx(source, PRIMARY_TOKEN_ACCESS, nullptr, SecurityImpersonation, TokenPrimary, &primary) == FALSE)
        {
            return {};
        }

        return handle_ptr(primary);
    }

    static handle_ptr get_standard_token(HANDLE current)
    {
        TOKEN_LINKED_TOKEN link{};
        DWORD extent = 0u;

        if(GetTokenInformation(current, TokenLinkedToken, &link, sizeof(link), &extent))
        {
            handle_ptr limited(link.LinkedToken);

            if(get_token_integrity(limited.get()) == SECURITY_MANDATORY_MEDIUM_RID)
            {
                if(auto primary = duplicate_primary_token(limited.get()))
                {
                    return primary;
                }
            }
        }

        auto shell_token = get_shell_token();
        auto primary = duplicate_primary_token(shell_token.get());
        REQUIRE(static_cast<bool>(primary), error_key_t::operation_failed);
        return primary;
    }

    static void execute_from_shell(const wstring &program, const wstring &argument, const wstring &directory, const wchar_t *verb)
    {
        get_shell_token();
        HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        REQUIRE(SUCCEEDED(status) || (status == RPC_E_CHANGED_MODE), error_key_t::operation_failed);

        unique_ptr<void, decltype([](void *)
        {
            CoUninitialize();
        })>

        apartment(SUCCEEDED(status) ? static_cast<void *>(&status) : nullptr);
        using Microsoft::WRL::ComPtr;
        ComPtr<IShellWindows> window_list;
        REQUIRE(SUCCEEDED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(window_list.GetAddressOf()))), error_key_t::operation_failed);
        VARIANT location{};
        V_VT(&location) = VT_I4;
        V_I4(&location) = CSIDL_DESKTOP;
        VARIANT root{};
        LONG desktop_window = 0;
        ComPtr<IDispatch> dispatch;
        REQUIRE((window_list->FindWindowSW(&location, &root, SWC_DESKTOP, &desktop_window, SWFO_NEEDDISPATCH, dispatch.GetAddressOf()) == S_OK) && dispatch, error_key_t::operation_failed);
        ComPtr<IServiceProvider> provider;
        REQUIRE(SUCCEEDED(dispatch.As(&provider)), error_key_t::operation_failed);
        ComPtr<IShellBrowser> browser;
        REQUIRE(SUCCEEDED(provider->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(browser.GetAddressOf()))), error_key_t::operation_failed);
        ComPtr<IShellView> view;
        REQUIRE(SUCCEEDED(browser->QueryActiveShellView(view.GetAddressOf())), error_key_t::operation_failed);
        ComPtr<IShellFolderViewDual> folder;
        REQUIRE(SUCCEEDED(view->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(folder.GetAddressOf()))), error_key_t::operation_failed);
        ComPtr<IDispatch> application;
        REQUIRE(SUCCEEDED(folder->get_Application(application.GetAddressOf())), error_key_t::operation_failed);
        ComPtr<IShellDispatch2> shell;
        REQUIRE(SUCCEEDED(application.As(&shell)), error_key_t::operation_failed);
        using string_ptr = unique_ptr<wchar_t, decltype(&SysFreeString)>;
        string_ptr file_text(SysAllocString(program.c_str()), SysFreeString);
        string_ptr argument_text(SysAllocString(argument.c_str()), SysFreeString);
        string_ptr directory_text(SysAllocString(directory.c_str()), SysFreeString);
        string_ptr verb_text(SysAllocString(verb), SysFreeString);
        REQUIRE((file_text && argument_text) && (directory_text && verb_text), error_key_t::operation_failed);
        VARIANT parameter{};
        V_VT(&parameter) = VT_BSTR;
        V_BSTR(&parameter) = argument_text.get();
        VARIANT working_directory{};
        V_VT(&working_directory) = VT_BSTR;
        V_BSTR(&working_directory) = directory_text.get();
        VARIANT operation{};
        V_VT(&operation) = VT_BSTR;
        V_BSTR(&operation) = verb_text.get();
        VARIANT show{};
        V_VT(&show) = VT_I4;
        V_I4(&show) = SW_SHOWNORMAL;
        REQUIRE(SUCCEEDED(shell->ShellExecute(file_text.get(), parameter, working_directory, operation, show)), error_key_t::operation_failed);
    }

    static handle_ptr execute_with_shell(const wstring &program, const wstring &argument, const wstring &directory, const wchar_t *verb)
    {
        SHELLEXECUTEINFOW launch{};
        launch.cbSize = sizeof(launch);
        launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        launch.lpFile = program.c_str();
        launch.lpParameters = argument.empty() ? nullptr : argument.c_str();
        launch.lpDirectory = directory.empty() ? nullptr : directory.c_str();
        launch.lpVerb = verb;
        launch.nShow = SW_SHOWNORMAL;

        if(!ShellExecuteExW(&launch))
        {
            fail(error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(program)), to_string(GetLastError())});
        }

        return handle_ptr(launch.hProcess);
    }

    static bool is_environment_name(const wstring &entry, const wstring &name)
    {
        size_t search_start = entry.starts_with(L'=') ? size_t{1u} : size_t{0u};
        size_t separator = entry.find(L'=', search_start);

        if(separator == wstring::npos)
        {
            return false;
        }

        REQUIRE((separator <= static_cast<size_t>(numeric_limits<int32_t>::max())) && (name.size() <= static_cast<size_t>(numeric_limits<int32_t>::max())), error_key_t::process_launch_failed);
        return CompareStringOrdinal(entry.c_str(), static_cast<int32_t>(separator), name.c_str(), static_cast<int32_t>(name.size()), TRUE) == CSTR_EQUAL;
    }

    static vector<wchar_t> build_environment(const vector<pair<wstring, wstring>> &override_list, HANDLE token)
    {
        if(override_list.empty())
        {
            return {};
        }

        void *user_environment = nullptr;
        REQUIRE((token == nullptr) || CreateEnvironmentBlock(&user_environment, token, FALSE), error_key_t::process_launch_failed);
        unique_ptr<void, decltype(&DestroyEnvironmentBlock)> user(user_environment, DestroyEnvironmentBlock);
        unique_ptr<wchar_t, decltype(&FreeEnvironmentStringsW)> current(token ? nullptr : GetEnvironmentStringsW(), FreeEnvironmentStringsW);
        const auto *source = token ? static_cast<const wchar_t *>(user.get()) : current.get();
        REQUIRE(source != nullptr, error_key_t::process_launch_failed);
        vector<wstring> entry_list;

        for(const wchar_t *cursor = source;*cursor != L'\0';cursor += wcslen(cursor) + size_t{1u})
        {
            wstring entry(cursor);

            bool replaced = any_of(override_list.begin(), override_list.end(), [&entry](const auto &replacement)
            {
                return is_environment_name(entry, replacement.first);
            });

            if(!replaced)
            {
                entry_list.push_back(move(entry));
            }
        }

        for(size_t index = 0u;index < override_list.size();index++)
        {
            const auto &[name, value] = override_list[index];
            REQUIRE(((!name.empty() && (name.find(L'=') == wstring::npos)) && (name.find(L'\0') == wstring::npos)) && (value.find(L'\0') == wstring::npos), error_key_t::process_launch_failed);

            for(size_t previous = 0u;previous < index;previous++)
            {
                REQUIRE(!is_environment_name(override_list[previous].first + L"=", name), error_key_t::process_launch_failed);
            }

            entry_list.push_back((name + L"=") + value);
        }

        sort(entry_list.begin(), entry_list.end(), [](const wstring &left, const wstring &right)
        {
            return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
        });

        vector<wchar_t> result;

        for(const wstring &entry : entry_list)
        {
            result.insert(result.end(), entry.begin(), entry.end());
            result.push_back(L'\0');
        }

        result.push_back(L'\0');

        if(result.size() == 1u)
        {
            result.push_back(L'\0');
        }

        return result;
    }

    static wstring quote_argument(const wstring &argument)
    {
        wstring result(1u, L'"');
        size_t backslash_count = 0u;

        for(wchar_t character : argument)
        {
            if(character == L'\\')
            {
                backslash_count++;
                continue;
            }

            result.append(backslash_count, L'\\');

            if(character == L'"')
            {
                result.append(backslash_count, L'\\');
                result += L'\\';
            }

            backslash_count = 0u;
            result += character;
        }

        result.append(backslash_count, L'\\');
        result.append(backslash_count, L'\\');
        result += L'"';
        return result;
    }

    uint32_t launch_process(const filesystem::path &executable, const vector<u32string> &argument_list, const process_launch_option_t &option)
    {
        wstring program = executable.native();
        vector<string> failure_argument_list{convert_u32str_to_str(convert_wstr_to_u32str(program)), to_string(ERROR_INVALID_PARAMETER)};
        REQUIRE((!program.empty() && (program.find(L'\0') == wstring::npos)) && (program.find(L'"') == wstring::npos), error_key_t::process_launch_failed, failure_argument_list);
        wstring command = quote_argument(program);

        for(const auto &argument : argument_list)
        {
            REQUIRE(argument.find(U'\0') == u32string::npos, error_key_t::process_launch_failed, failure_argument_list);
            command += L' ';
            command += quote_argument(convert_u32str_to_wstr(argument));
        }

        wstring directory = option.working_directory.empty() ? executable.parent_path().native() : option.working_directory.native();
        REQUIRE(directory.find(L'\0') == wstring::npos, error_key_t::process_launch_failed, failure_argument_list);
        auto current = get_process_token(GetCurrentProcess());
        bool elevated = get_token_integrity(current.get()) >= SECURITY_MANDATORY_HIGH_RID;
        REQUIRE(!option.run_as_administrator || elevated, error_key_t::administrator_privilege_required);
        auto limited = (elevated && !option.run_as_administrator) ? get_standard_token(current.get()) : handle_ptr{};
        vector<wchar_t> environment = build_environment(option.environment_list, limited.get());
        STARTUPINFOW startup{};
        startup.cb = static_cast<DWORD>(sizeof(startup));
        PROCESS_INFORMATION child{};
        DWORD creation_flag = CREATE_NO_WINDOW;

        if(!environment.empty())
        {
            creation_flag |= CREATE_UNICODE_ENVIRONMENT;
        }

        const wchar_t *application = executable.has_parent_path() ? program.c_str() : nullptr;
        BOOL started = limited ? CreateProcessWithTokenW(limited.get(), 0u, application, command.data(), creation_flag, environment.empty() ? nullptr : environment.data(), directory.empty() ? nullptr : directory.c_str(), &startup, &child) : CreateProcessW(application, command.data(), nullptr, nullptr, FALSE, creation_flag, environment.empty() ? nullptr : environment.data(), directory.empty() ? nullptr : directory.c_str(), &startup, &child);

        if(!started)
        {
            fail(error_key_t::process_launch_failed, vector<string>{convert_u32str_to_str(convert_wstr_to_u32str(program)), to_string(GetLastError())});
        }

        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
        return static_cast<uint32_t>(child.dwProcessId);
    }

    bool get_process_is_administrator()
    {
        auto token = get_process_token(GetCurrentProcess());
        return get_token_integrity(token.get()) >= SECURITY_MANDATORY_HIGH_RID;
    }

    void open_process_path(const filesystem::path &path, bool run_as_administrator)
    {
        auto target = filesystem::absolute(path).lexically_normal();
        bool elevated = get_process_is_administrator();
        REQUIRE(!run_as_administrator || elevated, error_key_t::administrator_privilege_required);

        if(elevated && !run_as_administrator)
        {
            execute_from_shell(target.native(), {}, target.parent_path().native(), L"open");
        }
        else
        {
            if(run_as_administrator && (CompareStringOrdinal(target.extension().c_str(), -1, L".msi", -1, TRUE) == CSTR_EQUAL))
            {
                wchar_t system_directory[MAX_PATH]{};
                UINT extent = GetSystemDirectoryW(system_directory, MAX_PATH);
                REQUIRE((extent != 0u) && (extent < MAX_PATH), error_key_t::operation_failed);
                auto installer = filesystem::path(system_directory) / L"msiexec.exe";
                execute_with_shell(installer.native(), L"/i " + quote_argument(target.native()), target.parent_path().native(), L"runas");
                return;
            }

            execute_with_shell(target.native(), {}, target.parent_path().native(), run_as_administrator ? L"runas" : L"open");
        }
    }
}