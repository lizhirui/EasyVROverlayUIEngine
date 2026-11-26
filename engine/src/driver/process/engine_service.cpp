#include "engine_service.h"
#include "application_environment.h"
#include "process_watch.h"
#include "common/error.h"
#include <Windows.h>
#include <Aclapi.h>
#include <Objbase.h>
#include <Sddl.h>
#include <Shellapi.h>
#include <Shlobj.h>
#include <Userenv.h>
#include <Wtsapi32.h>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

using namespace std;

class engine_service::implementation
{
    private:
        using handle_ptr = unique_ptr<void, decltype([](HANDLE value)
        {
            CloseHandle(value);
        })>;

        using scm_ptr = unique_ptr<remove_pointer_t<SC_HANDLE>, decltype([](SC_HANDLE value)
        {
            CloseServiceHandle(value);
        })>;

        using security_ptr = unique_ptr<void, decltype([](void *value)
        {
            LocalFree(value);
        })>;

        static constexpr wchar_t SERVICE_NAME[] = L"EasyVROverlayUIEngine";
        static constexpr wchar_t ENGINE_NAME[] = L"easyvrui_engine.exe";
        static constexpr wchar_t SERVICE_NAME_FILE[] = L"easyvrui_service.exe";
        static constexpr wchar_t SCREEN_HELPER_NAME[] = L"easyvrui_screen_helper.exe";
        static constexpr DWORD POLL_INTERVAL = 1000u;
        static constexpr DWORD STOP_TIMEOUT = 8000u;
        static constexpr DWORD SCM_TIMEOUT = 20000u;
        static constexpr chrono::seconds RESTART_INTERVAL{5};
        static constexpr DWORD CONTROL_ACCESS_MASK = SERVICE_QUERY_STATUS | SERVICE_START | SERVICE_STOP;
        SERVICE_STATUS_HANDLE status = nullptr;
        handle_ptr service_stop;
        handle_ptr state_changed;
        handle_ptr child_stop;
        handle_ptr lifetime;
        handle_ptr job;
        handle_ptr process;
        handle_ptr helper_process;
        DWORD active_session = 0xffffffffu;
        LUID logon_id{};
        chrono::steady_clock::time_point next_start;

        static void check_windows(bool ok, string_view operation, optional<DWORD> error = nullopt, const source_location &location = source_location::current())
        {
            if(!ok)
            {
                fail(error_key_t::unknown, ((string(operation) + " (") + to_string(error.value_or(GetLastError()))) + ")", location, operation);
            }
        }

        static bool is_same_path(const filesystem::path &left, const filesystem::path &right)
        {
            return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
        }

        static filesystem::path verify_installation(const filesystem::path &directory, bool required)
        {
            auto drive = directory.root_name().native();
            REQUIRE(directory.is_absolute() && (drive.size() == 2u), error_key_t::unknown, "Installation requires a local absolute path with a drive letter");
            auto letter = drive.front();
            REQUIRE((((letter >= L'A') && (letter <= L'Z')) || ((letter >= L'a') && (letter <= L'z'))) && (drive.back() == L':'), error_key_t::unknown, "Installation requires a local drive letter");
            REQUIRE(directory.native().find_first_of(L"\"%<>|?*\r\n\t") == wstring::npos, error_key_t::unknown, "Unsupported character in installation path");
            REQUIRE(directory.native().find(L':', drive.size()) == wstring::npos, error_key_t::unknown, "Installation requires a directory path");
            UINT drive_type = GetDriveTypeW(directory.root_path().make_preferred().c_str());
            REQUIRE((drive_type == DRIVE_FIXED) || ((drive_type == DRIVE_REMOVABLE) || (drive_type == DRIVE_RAMDISK)), error_key_t::unknown, "Installation requires a local disk");
            auto normalized = directory.lexically_normal().make_preferred();

            if(!normalized.has_filename() && normalized.has_relative_path())
            {
                normalized = normalized.parent_path();
            }

            REQUIRE(normalized.has_relative_path(), error_key_t::unknown, "Choose an installation directory below the disk root");

            for(const auto &part : normalized.relative_path())
            {
                const auto &name = part.native();
                REQUIRE(!name.empty() && ((name.back() != L'.') && (name.back() != L' ')), error_key_t::unknown, "Installation path names cannot end in a dot or space");
            }

            if(required)
            {
                auto bin = normalized / L"bin";
                REQUIRE((filesystem::is_regular_file(bin / SERVICE_NAME_FILE) && filesystem::is_regular_file(bin / ENGINE_NAME)) && filesystem::is_regular_file(bin / SCREEN_HELPER_NAME), error_key_t::unknown, "Installation requires bin\\easyvrui_service.exe, bin\\easyvrui_engine.exe and bin\\easyvrui_screen_helper.exe");
            }

            return normalized;
        }

        static void verify_service_installation(const filesystem::path &directory, bool required)
        {
            auto normalized = verify_installation(directory, required);
            wchar_t volume_name[MAX_PATH]{};
            check_windows(GetVolumeNameForVolumeMountPointW(normalized.root_path().c_str(), volume_name, MAX_PATH) != FALSE, "GetVolumeNameForVolumeMountPointW");
        }

        static bool is_elevated(HANDLE token)
        {
            TOKEN_ELEVATION info{};
            DWORD extent = 0u;
            check_windows(GetTokenInformation(token, TokenElevation, &info, sizeof(info), &extent) != FALSE, "GetTokenInformation(TokenElevation)");
            return info.TokenIsElevated != 0u;
        }

        static bool has_admin_token()
        {
            HANDLE raw = nullptr;
            check_windows(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw) != FALSE, "OpenProcessToken");
            handle_ptr token(raw);
            return is_elevated(token.get());
        }

        static int32_t elevate_install(const filesystem::path &script, const filesystem::path &destination)
        {
            verify_service_installation(destination, false);
            REQUIRE(script.is_absolute() && is_same_path(script.filename(), L"install.bat"), error_key_t::unknown, "Expected an absolute install.bat path");
            REQUIRE(script.native().find_first_of(L"\"%\r\n") == wstring::npos, error_key_t::unknown, "Unsupported character in installation path");
            wchar_t system_directory[MAX_PATH]{};
            UINT length = GetSystemDirectoryW(system_directory, MAX_PATH);
            check_windows((length != 0u) && (length < MAX_PATH), "GetSystemDirectoryW");
            auto command = filesystem::path(system_directory) / L"cmd.exe";
            auto parameter = (((L"/d /v:off /s /c \"\"" + script.native()) + L"\" \"") + destination.native()) + L"\"\"";
            auto directory = script.parent_path();
            SHELLEXECUTEINFOW launch{};
            launch.cbSize = sizeof(launch);
            launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
            launch.lpVerb = L"runas";
            launch.lpFile = command.c_str();
            launch.lpParameters = parameter.c_str();
            launch.lpDirectory = directory.c_str();
            launch.nShow = SW_SHOWNORMAL;
            check_windows(ShellExecuteExW(&launch) != FALSE, "ShellExecuteExW(runas)");
            handle_ptr elevated(launch.hProcess);
            check_windows(elevated && (WaitForSingleObject(elevated.get(), INFINITE) == WAIT_OBJECT_0), "WaitForSingleObject");
            DWORD code = 0u;
            check_windows(GetExitCodeProcess(elevated.get(), &code) != FALSE, "GetExitCodeProcess");
            return static_cast<int32_t>(code);
        }

        static SERVICE_STATUS_PROCESS query_status(SC_HANDLE service)
        {
            SERVICE_STATUS_PROCESS current{};
            DWORD extent = 0u;
            check_windows(QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&current), sizeof(current), &extent) != FALSE, "QueryServiceStatusEx");
            return current;
        }

        static void wait_for_state(SC_HANDLE service, DWORD pending, DWORD expected)
        {
            auto deadline = chrono::steady_clock::now() + chrono::milliseconds(SCM_TIMEOUT);

            for(;;)
            {
                auto current = query_status(service);

                if(current.dwCurrentState == expected)
                {
                    return;
                }

                bool stopping = (pending == SERVICE_STOP_PENDING) && (current.dwCurrentState == SERVICE_RUNNING);
                check_windows(((current.dwCurrentState == pending) || stopping) && (chrono::steady_clock::now() < deadline), "Wait for service state", current.dwWin32ExitCode);
                Sleep(100u);
            }
        }

        static void stop_registered_service(SC_HANDLE service)
        {
            auto current = query_status(service);

            if(current.dwCurrentState == SERVICE_START_PENDING)
            {
                wait_for_state(service, SERVICE_START_PENDING, SERVICE_RUNNING);
                current = query_status(service);
            }

            if(current.dwCurrentState == SERVICE_STOPPED)
            {
                return;
            }

            if(current.dwCurrentState != SERVICE_STOP_PENDING)
            {
                SERVICE_STATUS updated{};
                bool stopped = ControlService(service, SERVICE_CONTROL_STOP, &updated) != FALSE;
                DWORD error = GetLastError();
                check_windows(stopped || (error == ERROR_SERVICE_NOT_ACTIVE), "ControlService(STOP)", error);
            }

            wait_for_state(service, SERVICE_STOP_PENDING, SERVICE_STOPPED);
        }

        static int32_t manage_registration(wstring_view action)
        {
            DWORD manager_access = (action == L"--install") ? (SC_MANAGER_CONNECT | SC_MANAGER_CREATE_SERVICE) : SC_MANAGER_CONNECT;
            scm_ptr manager(OpenSCManagerW(nullptr, nullptr, manager_access));
            check_windows(manager != nullptr, "OpenSCManagerW");
            DWORD service_access = CONTROL_ACCESS_MASK;

            if(action == L"--install")
            {
                service_access |= SERVICE_CHANGE_CONFIG;
            }
            else if(action == L"--uninstall")
            {
                service_access |= DELETE;
            }
            else if(action == L"--status")
            {
                service_access = SERVICE_QUERY_STATUS;
            }

            scm_ptr service(OpenServiceW(manager.get(), SERVICE_NAME, service_access));
            DWORD open_error = GetLastError();

            if(action == L"--install")
            {
                auto executable = get_application_path();
                verify_service_installation(executable.parent_path().parent_path(), true);
                REQUIRE(is_same_path(executable.filename(), SERVICE_NAME_FILE) && is_same_path(executable.parent_path().filename(), L"bin"), error_key_t::unknown, "Run --install from the installed service executable");
                auto command = (L"\"" + executable.native()) + L"\" --service";

                if(!service)
                {
                    check_windows(open_error == ERROR_SERVICE_DOES_NOT_EXIST, "OpenServiceW", open_error);
                    service.reset(CreateServiceW(manager.get(), SERVICE_NAME, SERVICE_NAME, service_access, SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, command.c_str(), nullptr, nullptr, nullptr, L"LocalSystem", nullptr));
                    check_windows(service != nullptr, "CreateServiceW");
                }
                else
                {
                    stop_registered_service(service.get());
                    check_windows(ChangeServiceConfigW(service.get(), SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, command.c_str(), nullptr, nullptr, nullptr, L"LocalSystem", nullptr, SERVICE_NAME) != FALSE, "ChangeServiceConfigW");
                }

                return 0;
            }

            if((!service && (open_error == ERROR_SERVICE_DOES_NOT_EXIST)) && (((action == L"--status") || (action == L"--stop-if-present")) || (action == L"--uninstall")))
            {
                if(action == L"--status")
                {
                    cout << "not installed\n";
                }

                return 0;
            }

            check_windows(service != nullptr, "OpenServiceW", open_error);

            if(action == L"--status")
            {
                auto current = query_status(service.get());
                const char *name = "pending";

                if(current.dwCurrentState == SERVICE_RUNNING)
                {
                    name = "running";
                }
                else if(current.dwCurrentState == SERVICE_STOPPED)
                {
                    name = "stopped";
                }

                (((cout << name) << " pid=") << current.dwProcessId) << '\n';
            }
            else if(action == L"--start")
            {
                bool started = StartServiceW(service.get(), 0u, nullptr) != FALSE;
                DWORD error = GetLastError();
                check_windows(started || (error == ERROR_SERVICE_ALREADY_RUNNING), "StartServiceW", error);
                wait_for_state(service.get(), SERVICE_START_PENDING, SERVICE_RUNNING);
            }
            else
            {
                stop_registered_service(service.get());

                if(action == L"--uninstall")
                {
                    check_windows(DeleteService(service.get()) != FALSE, "DeleteService");
                }
            }

            return 0;
        }

        static handle_ptr get_session_token(DWORD session)
        {
            HANDLE raw = nullptr;

            if((session == 0xffffffffu) || !WTSQueryUserToken(session, &raw))
            {
                return {};
            }

            handle_ptr token(raw);

            if(is_elevated(token.get()))
            {
                return token;
            }

            TOKEN_LINKED_TOKEN info{};
            DWORD extent = 0u;

            if(!GetTokenInformation(token.get(), TokenLinkedToken, &info, sizeof(info), &extent))
            {
                return token;
            }

            handle_ptr linked(info.LinkedToken);

            if(!is_elevated(linked.get()))
            {
                return token;
            }

            raw = nullptr;
            check_windows(DuplicateTokenEx(linked.get(), TOKEN_ALL_ACCESS, nullptr, SecurityImpersonation, TokenPrimary, &raw) != FALSE, "DuplicateTokenEx");
            return handle_ptr(raw);
        }

        static handle_ptr get_system_session_token(DWORD session)
        {
            HANDLE source = nullptr;
            check_windows(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &source) != FALSE, "OpenProcessToken");
            handle_ptr service_token(source);
            HANDLE target = nullptr;
            check_windows(DuplicateTokenEx(service_token.get(), TOKEN_ALL_ACCESS, nullptr, SecurityImpersonation, TokenPrimary, &target) != FALSE, "DuplicateTokenEx(System)");
            handle_ptr result(target);
            check_windows(SetTokenInformation(result.get(), TokenSessionId, &session, sizeof(session)) != FALSE, "SetTokenInformation(TokenSessionId)");
            return result;
        }

        static security_ptr create_supervision_security(HANDLE token)
        {
            DWORD extent = 0u;
            GetTokenInformation(token, TokenLogonSid, nullptr, 0u, &extent);
            check_windows(extent != 0u, "GetTokenInformation(TokenLogonSid)");
            vector<uint8_t> buffer(extent);
            check_windows(GetTokenInformation(token, TokenLogonSid, buffer.data(), extent, &extent) != FALSE, "GetTokenInformation(TokenLogonSid)");
            const auto *group = reinterpret_cast<const TOKEN_GROUPS *>(buffer.data());
            REQUIRE(group->GroupCount == 1u, error_key_t::unknown, "Expected a single logon SID");
            LPWSTR sid = nullptr;
            check_windows(ConvertSidToStringSidW(group->Groups[0u].Sid, &sid) != FALSE, "ConvertSidToStringSidW");
            security_ptr sid_storage(sid);
            auto policy = (wstring(L"D:P(A;;GA;;;SY)(A;;0x00100001;;;") + sid) + L")";
            PSECURITY_DESCRIPTOR descriptor = nullptr;
            check_windows(ConvertStringSecurityDescriptorToSecurityDescriptorW(policy.c_str(), SDDL_REVISION_1, &descriptor, nullptr) != FALSE, "ConvertStringSecurityDescriptorToSecurityDescriptorW");
            return security_ptr(descriptor);
        }

        void start_engine(HANDLE token, DWORD session, LUID authentication_id)
        {
            auto directory = get_application_directory();
            auto binary = directory / ENGINE_NAME;
            auto helper_binary = directory / SCREEN_HELPER_NAME;
            process_watch::stop_existing_instance_list(binary, static_cast<uint32_t>(session));
            process_watch::stop_existing_instance_list(helper_binary, static_cast<uint32_t>(session));
            GUID id{};
            HRESULT generated = CoCreateGuid(&id);
            check_windows(SUCCEEDED(generated), "CoCreateGuid", static_cast<DWORD>(generated));
            wchar_t text[40u]{};
            check_windows(StringFromGUID2(id, text, static_cast<int32_t>(size(text))) != 0, "StringFromGUID2");
            auto name = wstring(L"Global\\EasyVRUIEngine-") + text;
            auto stop_name = name + L"-stop";
            auto lifetime_name = name + L"-lifetime";
            auto pipe_name = wstring(L"\\\\.\\pipe\\EasyVRUIScreen-") + text;
            auto descriptor = create_supervision_security(token);
            SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), descriptor.get(), FALSE};
            SetLastError(ERROR_SUCCESS);
            handle_ptr next_stop(CreateEventW(&security, TRUE, FALSE, stop_name.c_str()));
            DWORD event_error = GetLastError();
            check_windows(next_stop && (event_error != ERROR_ALREADY_EXISTS), "CreateEventW", event_error);
            SetLastError(ERROR_SUCCESS);
            handle_ptr next_lifetime(CreateMutexW(&security, TRUE, lifetime_name.c_str()));
            DWORD mutex_error = GetLastError();
            check_windows(next_lifetime && (mutex_error != ERROR_ALREADY_EXISTS), "CreateMutexW", mutex_error);
            handle_ptr next_job(CreateJobObjectW(nullptr, nullptr));
            check_windows(next_job != nullptr, "CreateJobObjectW");
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
            limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            check_windows(SetInformationJobObject(next_job.get(), JobObjectExtendedLimitInformation, &limit, sizeof(limit)) != FALSE, "SetInformationJobObject");
            SIZE_T extent = 0u;
            InitializeProcThreadAttributeList(nullptr, 1u, 0u, &extent);
            check_windows(extent != 0u, "InitializeProcThreadAttributeList");
            vector<uint8_t> buffer(extent);
            auto attribute = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
            check_windows(InitializeProcThreadAttributeList(attribute, 1u, 0u, &extent) != FALSE, "InitializeProcThreadAttributeList");
            unique_ptr<remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, decltype(&DeleteProcThreadAttributeList)> attributes(attribute, DeleteProcThreadAttributeList);
            HANDLE job_handle = next_job.get();
            check_windows(UpdateProcThreadAttribute(attributes.get(), 0u, PROC_THREAD_ATTRIBUTE_JOB_LIST, &job_handle, sizeof(job_handle), nullptr, nullptr) != FALSE, "UpdateProcThreadAttribute(JOB_LIST)");
            void *raw_environment = nullptr;
            check_windows(CreateEnvironmentBlock(&raw_environment, token, FALSE) != FALSE, "CreateEnvironmentBlock");
            unique_ptr<void, decltype(&DestroyEnvironmentBlock)> environment(raw_environment, DestroyEnvironmentBlock);
            STARTUPINFOEXW startup{};
            startup.StartupInfo.cb = sizeof(startup);
            wchar_t desktop[] = L"winsta0\\default";
            startup.StartupInfo.lpDesktop = desktop;
            startup.lpAttributeList = attributes.get();
            auto command = ((((((L"\"" + binary.native()) + L"\" --managed-engine ") + stop_name) + L" ") + lifetime_name) + L" ") + pipe_name;
            PROCESS_INFORMATION child{};
            check_windows(CreateProcessAsUserW(token, binary.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, environment.get(), directory.c_str(), &startup.StartupInfo, &child) != FALSE, "CreateProcessAsUserW(Engine)");
            handle_ptr engine_thread(child.hThread);
            handle_ptr engine_process(child.hProcess);
            process_watch engine_identity(static_cast<uint32_t>(child.dwProcessId));
            auto system_token = get_system_session_token(session);
            void *raw_system_environment = nullptr;
            check_windows(CreateEnvironmentBlock(&raw_system_environment, system_token.get(), FALSE) != FALSE, "CreateEnvironmentBlock(System)");
            unique_ptr<void, decltype(&DestroyEnvironmentBlock)> system_environment(raw_system_environment, DestroyEnvironmentBlock);
            auto helper_command = ((((((((((L"\"" + helper_binary.native()) + L"\" --screen-helper ") + pipe_name) + L" ") + to_wstring(child.dwProcessId)) + L" ") + to_wstring(engine_identity.get_creation_time())) + L" ") + stop_name) + L" ") + lifetime_name;
            PROCESS_INFORMATION helper{};
            check_windows(CreateProcessAsUserW(system_token.get(), helper_binary.c_str(), helper_command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, system_environment.get(), directory.c_str(), &startup.StartupInfo, &helper) != FALSE, "CreateProcessAsUserW(ScreenHelper)");
            handle_ptr helper_thread(helper.hThread);
            handle_ptr next_helper(helper.hProcess);
            check_windows(ResumeThread(helper_thread.get()) != static_cast<DWORD>(-1), "ResumeThread(ScreenHelper)");
            check_windows(ResumeThread(engine_thread.get()) != static_cast<DWORD>(-1), "ResumeThread(Engine)");
            child_stop = move(next_stop);
            lifetime = move(next_lifetime);
            job = move(next_job);
            process = move(engine_process);
            helper_process = move(next_helper);
            active_session = session;
            logon_id = authentication_id;
        }

        void stop_engine() noexcept
        {
            if(process || helper_process)
            {
                SetEvent(child_stop.get());
                bool engine_stopped = !process || (WaitForSingleObject(process.get(), STOP_TIMEOUT) == WAIT_OBJECT_0);
                bool helper_stopped = !helper_process || (WaitForSingleObject(helper_process.get(), STOP_TIMEOUT) == WAIT_OBJECT_0);

                if(!engine_stopped || !helper_stopped)
                {
                    job.reset();

                    if(process)
                    {
                        WaitForSingleObject(process.get(), STOP_TIMEOUT);
                    }

                    if(helper_process)
                    {
                        WaitForSingleObject(helper_process.get(), STOP_TIMEOUT);
                    }
                }

                job.reset();
                process.reset();
                helper_process.reset();
                ReleaseMutex(lifetime.get());
                lifetime.reset();
                child_stop.reset();
            }
        }

        void synchronize_session()
        {
            DWORD session = WTSGetActiveConsoleSessionId();
            auto token = get_session_token(session);

            if(!token)
            {
                stop_engine();
                return;
            }

            TOKEN_STATISTICS info{};
            DWORD extent = 0u;
            check_windows(GetTokenInformation(token.get(), TokenStatistics, &info, sizeof(info), &extent) != FALSE, "GetTokenInformation(TokenStatistics)");
            const auto &identity = info.AuthenticationId;
            bool engine_exited = process && (WaitForSingleObject(process.get(), 0u) != WAIT_TIMEOUT);
            bool helper_exited = helper_process && (WaitForSingleObject(helper_process.get(), 0u) != WAIT_TIMEOUT);

            if(process && (((((active_session != session) || (logon_id.LowPart != identity.LowPart)) || (logon_id.HighPart != identity.HighPart)) || engine_exited) || helper_exited))
            {
                stop_engine();
            }

            if((!process && (chrono::steady_clock::now() >= next_start)) && (WaitForSingleObject(service_stop.get(), 0u) == WAIT_TIMEOUT))
            {
                next_start = chrono::steady_clock::now() + RESTART_INTERVAL;
                start_engine(token.get(), session, identity);
            }
        }

        void publish_status(DWORD state, DWORD error = ERROR_SUCCESS) const noexcept
        {
            SERVICE_STATUS current{};
            current.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
            current.dwCurrentState = state;
            current.dwWin32ExitCode = error;

            if(state == SERVICE_RUNNING)
            {
                current.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN | SERVICE_ACCEPT_SESSIONCHANGE;
            }
            else if((state == SERVICE_START_PENDING) || (state == SERVICE_STOP_PENDING))
            {
                current.dwCheckPoint = 1u;
                current.dwWaitHint = SCM_TIMEOUT;
            }

            SetServiceStatus(status, &current);
        }

        static DWORD WINAPI handle_service_control(DWORD control, DWORD, void *, void *context) noexcept
        {
            auto &instance = *static_cast<implementation *>(context);

            if((control == SERVICE_CONTROL_STOP) || (control == SERVICE_CONTROL_SHUTDOWN))
            {
                SetEvent(instance.service_stop.get());
            }
            else if(control == SERVICE_CONTROL_SESSIONCHANGE)
            {
                SetEvent(instance.state_changed.get());
            }

            return NO_ERROR;
        }

        static void WINAPI run_service(DWORD, wchar_t *[]) noexcept
        {
            implementation instance;
            instance.status = RegisterServiceCtrlHandlerExW(SERVICE_NAME, &implementation::handle_service_control, &instance);

            if(instance.status == nullptr)
            {
                return;
            }

            instance.publish_status(SERVICE_START_PENDING);
            DWORD error = ERROR_SUCCESS;

            try
            {
                verify_service_installation(get_application_directory().parent_path(), true);
                instance.service_stop.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
                instance.state_changed.reset(CreateEventW(nullptr, FALSE, FALSE, nullptr));
                check_windows(instance.service_stop && instance.state_changed, "CreateEventW");
                HANDLE wait_list[]{instance.service_stop.get(), instance.state_changed.get()};
                instance.publish_status(SERVICE_RUNNING);

                while(WaitForSingleObject(instance.service_stop.get(), 0u) == WAIT_TIMEOUT)
                {
                    try
                    {
                        instance.synchronize_session();
                    }
                    catch(const exception &failure)
                    {
                        OutputDebugStringA(failure.what());
                    }

                    auto result = WaitForMultipleObjects(static_cast<DWORD>(size(wait_list)), wait_list, FALSE, POLL_INTERVAL);
                    check_windows(result != WAIT_FAILED, "WaitForMultipleObjects");
                }
            }
            catch(const exception &failure)
            {
                OutputDebugStringA(failure.what());
                error = ERROR_PROCESS_ABORTED;
            }

            instance.publish_status(SERVICE_STOP_PENDING);
            instance.stop_engine();
            instance.publish_status(SERVICE_STOPPED, error);
        }

    public:
        static int32_t run_command(int32_t count, wchar_t *argument_list[])
        {
            wstring_view action = (count > 1) ? argument_list[1] : L"";

            if((count == 2) && (action == L"--service"))
            {
                wstring name(SERVICE_NAME);
                SERVICE_TABLE_ENTRYW table[]{{name.data(), &implementation::run_service}, {nullptr, nullptr}};
                check_windows(StartServiceCtrlDispatcherW(table) != FALSE, "StartServiceCtrlDispatcherW");
                return 0;
            }

            if((count == 2) && (action == L"--is-elevated"))
            {
                return has_admin_token() ? 0 : 1;
            }

            if((count == 3) && (action == L"--check-install-root"))
            {
                verify_installation(argument_list[2], false);
                return 0;
            }

            if((count == 3) && (action == L"--check-service-root"))
            {
                verify_service_installation(argument_list[2], false);
                return 0;
            }

            if((count == 4) && (action == L"--elevate-install"))
            {
                return elevate_install(argument_list[2], argument_list[3]);
            }

            if((count == 2) && ((((((action == L"--install") || (action == L"--uninstall")) || (action == L"--start")) || (action == L"--stop")) || (action == L"--status")) || (action == L"--stop-if-present")))
            {
                return manage_registration(action);
            }

            cerr << "Usage: easyvrui_service.exe --install | --uninstall | --start | --stop | --status\n";
            return 2;
        }
};

int32_t engine_service::run_command(int32_t count, wchar_t *argument_list[])
{
    return implementation::run_command(count, argument_list);
}