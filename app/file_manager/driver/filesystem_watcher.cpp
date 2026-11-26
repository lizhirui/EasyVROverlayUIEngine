#include "filesystem_watcher.h"
#include <Windows.h>
#include <dbt.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

using namespace std;

class filesystem_watcher::implementation
{
    private:
        static constexpr UINT SHELL_MESSAGE = WM_APP + 1u;
        static constexpr wchar_t WINDOW_CLASS[] = L"EasyVRUIFileManagerFilesystemWatcher";
        static constexpr size_t BUFFER_WORD_COUNT = 16384u;
        inline static mutex window_class_gate;

        class directory_channel
        {
            private:
                HANDLE directory = INVALID_HANDLE_VALUE;
                HANDLE signal = nullptr;
                OVERLAPPED operation{};
                array<uint32_t, BUFFER_WORD_COUNT> buffer{};
                bool pending = false;
                DWORD transferred = 0u;

            public:
                directory_channel()
                {
                    signal = CreateEventW(nullptr, TRUE, FALSE, nullptr);

                    if(signal == nullptr)
                    {
                        throw system_error(static_cast<int>(GetLastError()), system_category(), "CreateEventW");
                    }
                }

                ~directory_channel()
                {
                    close_directory();
                    CloseHandle(signal);
                }

                void close_directory()
                {
                    if(directory != INVALID_HANDLE_VALUE)
                    {
                        if(pending)
                        {
                            CancelIoEx(directory, &operation);
                            DWORD ignored = 0u;
                            GetOverlappedResult(directory, &operation, &ignored, TRUE);
                        }

                        CloseHandle(directory);
                        directory = INVALID_HANDLE_VALUE;
                    }

                    pending = false;
                    ResetEvent(signal);
                }

                DWORD open_directory(const filesystem::path &path)
                {
                    close_directory();
                    directory = CreateFileW(path.c_str(), FILE_LIST_DIRECTORY, (FILE_SHARE_READ | FILE_SHARE_WRITE) | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
                    DWORD status = (directory == INVALID_HANDLE_VALUE) ? GetLastError() : arm_read();

                    if(status != ERROR_SUCCESS)
                    {
                        close_directory();
                    }

                    return status;
                }

                DWORD arm_read()
                {
                    if(directory == INVALID_HANDLE_VALUE)
                    {
                        return ERROR_INVALID_HANDLE;
                    }

                    ResetEvent(signal);
                    operation = {};
                    operation.hEvent = signal;
                    DWORD filter = ((FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME) | FILE_NOTIFY_CHANGE_SIZE) | (FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_ATTRIBUTES);
                    bool accepted = ReadDirectoryChangesW(directory, buffer.data(), static_cast<DWORD>(sizeof(buffer)), FALSE, filter, nullptr, &operation, nullptr) != FALSE;
                    DWORD status = accepted ? ERROR_SUCCESS : GetLastError();
                    pending = accepted || (status == ERROR_IO_PENDING);
                    return pending ? ERROR_SUCCESS : status;
                }

                DWORD finish_read()
                {
                    transferred = 0u;
                    bool complete = GetOverlappedResult(directory, &operation, &transferred, FALSE) != FALSE;
                    DWORD status = complete ? ERROR_SUCCESS : GetLastError();
                    pending = !complete && (status == ERROR_IO_INCOMPLETE);
                    ResetEvent(signal);
                    return status;
                }

                HANDLE get_signal() const
                {
                    return signal;
                }

                bool get_is_open() const
                {
                    return directory != INVALID_HANDLE_VALUE;
                }

                bool get_overflow() const
                {
                    return transferred == 0u;
                }

                bool contains_name(const wstring &name) const
                {
                    size_t offset = 0u;
                    auto data = reinterpret_cast<const uint8_t *>(buffer.data());

                    while((offset + offsetof(FILE_NOTIFY_INFORMATION, FileName)) <= static_cast<size_t>(transferred))
                    {
                        auto item = reinterpret_cast<const FILE_NOTIFY_INFORMATION *>(data + offset);
                        size_t length = static_cast<size_t>(item->FileNameLength) / sizeof(wchar_t);
                        size_t required = offsetof(FILE_NOTIFY_INFORMATION, FileName) + static_cast<size_t>(item->FileNameLength);

                        if(required > (static_cast<size_t>(transferred) - offset))
                        {
                            return true;
                        }

                        if(CompareStringOrdinal(item->FileName, static_cast<int>(length), name.data(), static_cast<int>(name.size()), TRUE) == CSTR_EQUAL)
                        {
                            return true;
                        }

                        if(item->NextEntryOffset == 0u)
                        {
                            break;
                        }

                        if(static_cast<size_t>(item->NextEntryOffset) > (static_cast<size_t>(transferred) - offset))
                        {
                            return true;
                        }

                        offset += static_cast<size_t>(item->NextEntryOffset);
                    }

                    return false;
                }
        };

        callback_t callback;
        mutex gate;
        condition_variable ready;
        optional<filesystem::path> requested_directory;
        uint64_t requested_revision = 0u;
        uint64_t ready_revision = 0u;
        uint32_t ready_error = 0u;
        bool finished = false;
        atomic<bool> stopping{false};
        HANDLE wake = nullptr;
        jthread worker;
        HWND message_window = nullptr;
        ULONG shell_registration = 0u;

        void notify(filesystem_change_t change)
        {
            if(stopping.load())
            {
                return;
            }

            callback(change);
        }

        static LRESULT CALLBACK window_procedure(HWND window, UINT message, WPARAM first, LPARAM second)
        {
            auto context = reinterpret_cast<implementation *>(GetWindowLongPtrW(window, GWLP_USERDATA));

            if(message == WM_NCCREATE)
            {
                auto creation = reinterpret_cast<const CREATESTRUCTW *>(second);
                context = static_cast<implementation *>(creation->lpCreateParams);
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(context));
            }

            if(context != nullptr)
            {
                try
                {
                    if(message == SHELL_MESSAGE)
                    {
                        PIDLIST_ABSOLUTE *identity = nullptr;
                        LONG event = 0;
                        HANDLE locked = SHChangeNotification_Lock(reinterpret_cast<HANDLE>(first), static_cast<DWORD>(second), &identity, &event);

                        if(locked != nullptr)
                        {
                            SHChangeNotification_Unlock(locked);
                        }

                        context->notify(filesystem_change_t{nullopt, 0u, true, locked == nullptr, 0u});
                        return 0;
                    }

                    if(message == WM_DEVICECHANGE)
                    {
                        if(((first == DBT_DEVICEARRIVAL) || (first == DBT_DEVICEREMOVECOMPLETE)) || (first == DBT_DEVNODES_CHANGED))
                        {
                            context->notify(filesystem_change_t{nullopt, 0u, true, false, 0u});
                        }

                        return TRUE;
                    }
                }
                catch(...)
                {
                    lock_guard lock(context->gate);
                    context->ready_error = ERROR_UNHANDLED_EXCEPTION;
                }
            }

            return DefWindowProcW(window, message, first, second);
        }

        void open_shell_subscription()
        {
            WNDCLASSEXW description{};
            description.cbSize = sizeof(description);
            description.hInstance = GetModuleHandleW(nullptr);
            description.lpfnWndProc = window_procedure;
            description.lpszClassName = WINDOW_CLASS;
            lock_guard class_guard(window_class_gate);

            if((RegisterClassExW(&description) == 0u) && (GetLastError() != ERROR_CLASS_ALREADY_EXISTS))
            {
                throw system_error(static_cast<int>(GetLastError()), system_category(), "RegisterClassExW");
            }

            message_window = CreateWindowExW(0u, WINDOW_CLASS, L"", 0u, 0, 0, 0, 0, nullptr, nullptr, description.hInstance, this);

            if(message_window == nullptr)
            {
                throw system_error(static_cast<int>(GetLastError()), system_category(), "CreateWindowExW");
            }

            PIDLIST_ABSOLUTE identity = nullptr;

            if(SUCCEEDED(SHGetKnownFolderIDList(FOLDERID_ComputerFolder, 0u, nullptr, &identity)))
            {
                SHChangeNotifyEntry entry{identity, FALSE};
                LONG event = (((SHCNE_DRIVEADD | SHCNE_DRIVEREMOVED) | (SHCNE_MEDIAINSERTED | SHCNE_MEDIAREMOVED)) | (SHCNE_NETSHARE | SHCNE_NETUNSHARE)) | (SHCNE_UPDATEITEM | SHCNE_UPDATEDIR);
                shell_registration = SHChangeNotifyRegister(message_window, SHCNRF_ShellLevel | SHCNRF_NewDelivery, event, SHELL_MESSAGE, 1, &entry);
                CoTaskMemFree(identity);

                if(shell_registration == 0u)
                {
                    throw system_error(static_cast<int>(GetLastError()), system_category(), "SHChangeNotifyRegister");
                }
            }
        }

        void close_shell_subscription()
        {
            if(shell_registration != 0u)
            {
                SHChangeNotifyDeregister(shell_registration);
                shell_registration = 0u;
            }

            lock_guard class_guard(window_class_gate);

            if(message_window != nullptr)
            {
                DestroyWindow(message_window);
                message_window = nullptr;
            }

            UnregisterClassW(WINDOW_CLASS, GetModuleHandleW(nullptr));
        }

        void run(stop_token stop)
        {
            HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

            try
            {
                open_shell_subscription();
                directory_channel current;
                directory_channel parent;
                optional<filesystem::path> directory;
                uint64_t revision = 0u;
                SetEvent(wake);

                while(!stop.stop_requested())
                {
                    static constexpr DWORD RETRY_DELAY = 1000u;
                    array<HANDLE, 3u> signal{wake, current.get_signal(), parent.get_signal()};
                    bool retry = directory && (!current.get_is_open() || (!parent.get_is_open() && (directory->parent_path() != (*directory))));
                    DWORD result = MsgWaitForMultipleObjectsEx(static_cast<DWORD>(signal.size()), signal.data(), retry ? RETRY_DELAY : INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);

                    if(stop.stop_requested())
                    {
                        break;
                    }

                    if(result == WAIT_OBJECT_0)
                    {
                        ResetEvent(wake);
                        {
                            lock_guard lock(gate);
                            directory = requested_directory;
                            revision = requested_revision;
                        }

                        current.close_directory();
                        parent.close_directory();
                        DWORD error = ERROR_SUCCESS;

                        if(directory)
                        {
                            error = current.open_directory(*directory);
                            auto ancestor = directory->parent_path();

                            if(!ancestor.empty() && (ancestor != (*directory)))
                            {
                                parent.open_directory(ancestor);
                            }
                        }

                        if(directory)
                        {
                            notify(filesystem_change_t{directory, revision, false, error != ERROR_SUCCESS, error});
                        }
                        {
                            lock_guard lock(gate);
                            ready_revision = revision;
                            ready_error = error;
                        }

                        ready.notify_all();
                    }
                    else if((result == (WAIT_OBJECT_0 + 1u)) || (result == (WAIT_OBJECT_0 + 2u)))
                    {
                        bool parent_event = result == (WAIT_OBJECT_0 + 2u);
                        auto &channel = parent_event ? parent : current;
                        DWORD error = channel.finish_read();
                        bool overflow = (error != ERROR_SUCCESS) || channel.get_overflow();
                        bool relevant = directory && (!parent_event || (overflow || channel.contains_name(directory->filename().wstring())));

                        if((error == ERROR_SUCCESS) || (error == ERROR_NOTIFY_ENUM_DIR))
                        {
                            error = channel.arm_read();
                        }

                        if(error != ERROR_SUCCESS)
                        {
                            channel.close_directory();
                        }

                        if(relevant)
                        {
                            if(parent_event)
                            {
                                DWORD reopened = current.open_directory(*directory);

                                if(reopened != ERROR_SUCCESS)
                                {
                                    error = reopened;
                                    overflow = true;
                                }
                            }

                            notify(filesystem_change_t{directory, revision, false, overflow, error});
                        }
                    }
                    else if((result == WAIT_TIMEOUT) && directory)
                    {
                        auto ancestor = directory->parent_path();

                        if((!parent.get_is_open() && !ancestor.empty()) && (ancestor != (*directory)))
                        {
                            parent.open_directory(ancestor);
                        }

                        if(!current.get_is_open() && (current.open_directory(*directory) == ERROR_SUCCESS))
                        {
                            notify(filesystem_change_t{directory, revision, false, true, ERROR_SUCCESS});
                        }
                    }
                    else if(result == (WAIT_OBJECT_0 + static_cast<DWORD>(signal.size())))
                    {
                        MSG message{};

                        while(!stop.stop_requested() && (PeekMessageW(&message, nullptr, 0u, 0u, PM_REMOVE) != FALSE))
                        {
                            TranslateMessage(&message);
                            DispatchMessageW(&message);
                        }
                    }
                    else
                    {
                        throw system_error(static_cast<int>(GetLastError()), system_category(), "MsgWaitForMultipleObjectsEx");
                    }
                }
            }
            catch(...)
            {
                lock_guard lock(gate);
                ready_error = ERROR_GEN_FAILURE;
            }

            close_shell_subscription();

            if(SUCCEEDED(apartment))
            {
                CoUninitialize();
            }
            {
                lock_guard lock(gate);
                finished = true;
            }

            ready.notify_all();
        }

    public:
        explicit implementation(callback_t value) : callback(move(value))
        {
            if(!callback)
            {
                throw invalid_argument("Filesystem watcher callback is required");
            }

            wake = CreateEventW(nullptr, TRUE, FALSE, nullptr);

            if(wake == nullptr)
            {
                throw system_error(static_cast<int>(GetLastError()), system_category(), "CreateEventW");
            }

            try
            {
                worker = jthread([this](stop_token stop)
                {
                    run(stop);
                });
            }
            catch(...)
            {
                CloseHandle(wake);
                throw;
            }
        }

        ~implementation()
        {
            stop();
            CloseHandle(wake);
        }

        uint64_t set_directory(optional<filesystem::path> directory)
        {
            lock_guard lock(gate);

            if(stopping.load())
            {
                return requested_revision;
            }

            requested_directory = move(directory);
            requested_revision++;
            SetEvent(wake);
            return requested_revision;
        }

        bool wait_until_ready(uint64_t revision, chrono::milliseconds timeout)
        {
            unique_lock lock(gate);

            bool signaled = ready.wait_for(lock, timeout, [&]()
            {
                return finished || (ready_revision >= revision);
            });

            return (signaled && !finished) && (ready_error == 0u);
        }

        void stop()
        {
            stopping.store(true);
            worker.request_stop();
            SetEvent(wake);

            if(worker.joinable())
            {
                CancelSynchronousIo(worker.native_handle());
                worker.join();
            }
        }
};

filesystem_watcher::filesystem_watcher(callback_t callback) : state(make_unique<implementation>(move(callback)))
{
}

filesystem_watcher::~filesystem_watcher() = default;

uint64_t filesystem_watcher::set_directory(optional<filesystem::path> directory)
{
    return state->set_directory(move(directory));
}

bool filesystem_watcher::wait_until_ready(uint64_t revision, chrono::milliseconds timeout)
{
    return state->wait_until_ready(revision, timeout);
}

void filesystem_watcher::stop()
{
    state->stop();
}