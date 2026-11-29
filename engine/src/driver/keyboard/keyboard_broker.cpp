#include "keyboard_broker.h"
#include "desktop_keyboard_input.h"
#include "common/error.h"
#include "core/service_runtime.h"
#include "driver/graphics/screen_helper_client.h"
#include "driver/graphics/screen_helper_protocol.h"
#include "driver/keyboard/keyboard_decoder.h"
#include "driver/keyboard/keyboard_policy.h"
#include <Windows.h>
#include <stop_token>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <condition_variable>
#include <cwchar>
#include <deque>
#include <exception>
#include <functional>
#include <future>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace std;

class keyboard_broker::implementation
{
    private:
        struct modifier_key_t
        {
            uint32_t generic;
            uint32_t left;
            uint32_t right;
        };

        struct remote_result_t
        {
            screen_helper_keyboard_sync_response_t response;
            vector<screen_helper_keyboard_packet_t> packet_list;
        };

        static constexpr uint32_t ASYNC_KEY_DOWN_MASK = 0x8000u;
        static constexpr uint8_t KEY_DOWN_MASK = 0x80u;
        static constexpr uint8_t KEY_TOGGLE_MASK = 0x01u;
        static constexpr uint32_t KEYBOARD_KEY_SHIFT = static_cast<uint32_t>(VK_SHIFT);
        static constexpr uint32_t KEYBOARD_KEY_CONTROL = static_cast<uint32_t>(VK_CONTROL);
        static constexpr uint32_t KEYBOARD_KEY_ALT = static_cast<uint32_t>(VK_MENU);
        static constexpr uint32_t KEYBOARD_KEY_LEFT_SHIFT = static_cast<uint32_t>(VK_LSHIFT);
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_SHIFT = static_cast<uint32_t>(VK_RSHIFT);
        static constexpr uint32_t KEYBOARD_KEY_LEFT_CONTROL = static_cast<uint32_t>(VK_LCONTROL);
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_CONTROL = static_cast<uint32_t>(VK_RCONTROL);
        static constexpr uint32_t KEYBOARD_KEY_LEFT_ALT = static_cast<uint32_t>(VK_LMENU);
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_ALT = static_cast<uint32_t>(VK_RMENU);
        static constexpr uint32_t KEYBOARD_KEY_LEFT_META = static_cast<uint32_t>(VK_LWIN);
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_META = static_cast<uint32_t>(VK_RWIN);
        static constexpr uint32_t KEYBOARD_KEY_CAPS_LOCK = static_cast<uint32_t>(VK_CAPITAL);
        static constexpr uint32_t KEYBOARD_KEY_NUM_LOCK = static_cast<uint32_t>(VK_NUMLOCK);
        static constexpr uint32_t KEYBOARD_KEY_SCROLL_LOCK = static_cast<uint32_t>(VK_SCROLL);
        static constexpr uint32_t KEYBOARD_KEY_PAUSE = static_cast<uint32_t>(VK_PAUSE);
        static constexpr uint32_t KEYBOARD_KEY_BREAK = static_cast<uint32_t>(VK_CANCEL);
        static constexpr uint32_t KEYBOARD_KEY_PRINT_SCREEN = static_cast<uint32_t>(VK_SNAPSHOT);
        static constexpr uint32_t SCAN_CODE_MASK = 0xffu;
        static constexpr uint32_t SCAN_PREFIX_MASK = 0xff00u;
        static constexpr uint32_t EXTENDED_SCAN_PREFIX = 0xe000u;
        static constexpr uint32_t BREAK_SCAN_CODE = 0x46u;
        static constexpr uint64_t FOCUS_LEASE_MILLISECOND = 500u;
        static constexpr uint32_t KEYBOARD_MESSAGE_WAIT_MILLISECOND = 5u;
        static constexpr size_t KEYBOARD_STATE_SIZE = 256u;
        static constexpr size_t MODIFIER_KEY_COUNT = 3u;
        static constexpr LRESULT SUPPRESSED_HOOK_RESULT = 1;
        static constexpr modifier_key_t SHIFT_MODIFIER{KEYBOARD_KEY_SHIFT, KEYBOARD_KEY_LEFT_SHIFT, KEYBOARD_KEY_RIGHT_SHIFT};
        static constexpr modifier_key_t CONTROL_MODIFIER{KEYBOARD_KEY_CONTROL, KEYBOARD_KEY_LEFT_CONTROL, KEYBOARD_KEY_RIGHT_CONTROL};
        static constexpr modifier_key_t ALT_MODIFIER{KEYBOARD_KEY_ALT, KEYBOARD_KEY_LEFT_ALT, KEYBOARD_KEY_RIGHT_ALT};
        static constexpr array<modifier_key_t, MODIFIER_KEY_COUNT> MODIFIER_KEY_LIST{SHIFT_MODIFIER, CONTROL_MODIFIER, ALT_MODIFIER};
        mutex state_mutex;
        keyboard_policy policy;
        keyboard_decoder decoder;
        deque<keyboard_packet_t> packet_queue;
        array<uint8_t, KEYBOARD_STATE_SIZE> key_state{};
        uint64_t window_id = 0u;
        uint64_t epoch = 0u;
        HHOOK hook = nullptr;
        bool body_reset_pending = false;
        bool remote_mode = false;
        wstring remote_pipe_name;
        HANDLE remote_pipe = INVALID_HANDLE_VALUE;
        condition_variable_any remote_condition;
        optional<screen_helper_keyboard_sync_request_t> remote_request;
        optional<remote_result_t> remote_result;
        bool remote_pending = false;
        bool remote_disconnected = false;
        wstring local_desktop_name;
        bool local_desktop_available = false;
        bool local_reset_pending = false;
        bool caps_lock_passthrough = false;
        bool num_lock_passthrough = false;
        bool scroll_lock_passthrough = false;
        exception_ptr worker_error;
        jthread worker;
        inline static atomic<implementation *> current = nullptr;
        friend class keyboard_broker;

        static wstring get_active_desktop_name()
        {
            HDESK active = OpenInputDesktop(0u, FALSE, DESKTOP_READOBJECTS);

            if(active == nullptr)
            {
                return {};
            }

            DWORD extent = 0u;
            GetUserObjectInformationW(active, UOI_NAME, nullptr, 0u, &extent);
            wstring result;

            if(extent != 0u)
            {
                result.resize(extent / sizeof(wchar_t), L'\0');

                if(GetUserObjectInformationW(active, UOI_NAME, result.data(), extent, &extent))
                {
                    result.resize(wcslen(result.c_str()));
                }
                else
                {
                    result.clear();
                }
            }

            CloseDesktop(active);
            return result;
        }

        void synchronize_local_desktop()
        {
            auto name = get_active_desktop_name();
            bool available = !name.empty();

            if(!available && !local_desktop_available)
            {
                return;
            }

            if(available && local_desktop_name.empty())
            {
                local_desktop_name = move(name);
                local_desktop_available = true;
                return;
            }

            if((available && local_desktop_available) && (CompareStringOrdinal(name.c_str(), -1, local_desktop_name.c_str(), -1, TRUE) == CSTR_EQUAL))
            {
                return;
            }

            if(available)
            {
                local_desktop_name = move(name);
            }

            local_desktop_available = available;
            lock_guard lock(state_mutex);
            key_state.fill(0u);
            key_state[KEYBOARD_KEY_CAPS_LOCK] = static_cast<uint8_t>(static_cast<uint16_t>(GetKeyState(VK_CAPITAL)) & static_cast<uint16_t>(KEY_TOGGLE_MASK));
            key_state[KEYBOARD_KEY_NUM_LOCK] = static_cast<uint8_t>(static_cast<uint16_t>(GetKeyState(VK_NUMLOCK)) & static_cast<uint16_t>(KEY_TOGGLE_MASK));
            policy.reset_transient_key_state();
            caps_lock_passthrough = false;
            num_lock_passthrough = false;
            scroll_lock_passthrough = false;
            packet_queue.clear();
            local_reset_pending = true;
        }

        void close_remote_pipe() noexcept
        {
            if(remote_pipe != INVALID_HANDLE_VALUE)
            {
                CloseHandle(remote_pipe);
                remote_pipe = INVALID_HANDLE_VALUE;
            }
        }

        bool connect_remote_pipe()
        {
            if(remote_pipe != INVALID_HANDLE_VALUE)
            {
                return true;
            }

            HANDLE value = CreateFileW(remote_pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0u, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);

            if(value == INVALID_HANDLE_VALUE)
            {
                return false;
            }

            remote_pipe = value;
            return true;
        }

        template <typename pointer_type, typename transfer_type>
        static bool transfer_remote(HANDLE pipe_handle, pointer_type buffer, size_t size, transfer_type transfer)
        {
            static constexpr DWORD REMOTE_TRANSFER_TIMEOUT = 200u;
            HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);

            if(ready == nullptr)
            {
                return false;
            }

            unique_ptr<void, decltype([](HANDLE event)
            {
                CloseHandle(event);
            })>

            event(ready);

            while(size != 0u)
            {
                OVERLAPPED operation{};
                operation.hEvent = event.get();
                ResetEvent(event.get());
                DWORD transferred = 0u;
                DWORD requested = static_cast<DWORD>(min(size, static_cast<size_t>(numeric_limits<DWORD>::max())));

                if(!transfer(pipe_handle, buffer, requested, &transferred, &operation))
                {
                    if(GetLastError() != ERROR_IO_PENDING)
                    {
                        return false;
                    }

                    if(!GetOverlappedResultEx(pipe_handle, &operation, &transferred, REMOTE_TRANSFER_TIMEOUT, FALSE))
                    {
                        CancelIoEx(pipe_handle, &operation);
                        GetOverlappedResult(pipe_handle, &operation, &transferred, TRUE);
                        return false;
                    }
                }

                if(transferred == 0u)
                {
                    return false;
                }

                buffer += transferred;
                size -= transferred;
            }

            return true;
        }

        static keyboard_packet_t decode_remote_packet(const screen_helper_keyboard_packet_t &source)
        {
            keyboard_packet_t packet;
            packet.owner = keyboard_lease_t{source.owner_window_id, source.owner_epoch, source.owner_deadline};
            packet.captured = source.captured;
            packet.key = source.key;
            packet.scan = source.scan;
            packet.down = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_DOWN) != 0u;
            packet.repeat = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_REPEAT) != 0u;
            packet.ime_switch = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_IME_SWITCH) != 0u;
            packet.language_switch = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_LANGUAGE_SWITCH) != 0u;
            packet.shift = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_SHIFT) != 0u;
            packet.ctrl = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_CTRL) != 0u;
            packet.alt = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_ALT) != 0u;
            packet.win = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_WIN) != 0u;
            packet.alt_gr = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_ALT_GR) != 0u;
            packet.alt_tap = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_ALT_TAP) != 0u;
            packet.caps_lock = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_CAPS_LOCK) != 0u;
            packet.num_lock = (source.flag_mask & screen_helper_keyboard_packet_t::FLAG_NUM_LOCK) != 0u;
            return packet;
        }

        optional<remote_result_t> exchange_remote(const screen_helper_keyboard_sync_request_t &request)
        {
            remote_result_t result;
            auto &response = result.response;

            if(!connect_remote_pipe())
            {
                return nullopt;
            }

            if(!transfer_remote(remote_pipe, reinterpret_cast<const uint8_t *>(&request), sizeof(request), WriteFile) || !transfer_remote(remote_pipe, reinterpret_cast<uint8_t *>(&response), sizeof(response), ReadFile))
            {
                close_remote_pipe();
                return nullopt;
            }

            if((((response.magic != screen_helper_request_t::MAGIC) || (response.version != screen_helper_request_t::VERSION)) || (response.screenshot_target > screenshot_target_t::window)) || ((response.packet_count > screen_helper_keyboard_sync_response_t::MAXIMUM_PACKET_COUNT) || ((response.shortcut_only != 0u) && (response.packet_count != 0u))))
            {
                close_remote_pipe();
                return nullopt;
            }

            result.packet_list.resize(response.packet_count);

            if(!result.packet_list.empty() && !transfer_remote(remote_pipe, reinterpret_cast<uint8_t *>(result.packet_list.data()), result.packet_list.size() * sizeof(screen_helper_keyboard_packet_t), ReadFile))
            {
                close_remote_pipe();
                return nullopt;
            }

            return result;
        }

        void run_remote(stop_token stopping)
        {
            while(!stopping.stop_requested())
            {
                screen_helper_keyboard_sync_request_t request;
                {
                    unique_lock lock(state_mutex);

                    remote_condition.wait(lock, stopping, [this]()
                    {
                        return remote_request.has_value();
                    });

                    if(stopping.stop_requested())
                    {
                        break;
                    }

                    request = *remote_request;
                    remote_request.reset();
                }

                auto result = exchange_remote(request);
                lock_guard lock(state_mutex);
                remote_result = move(result);
                remote_disconnected = !remote_result;
                remote_pending = false;
            }

            close_remote_pipe();
        }

        void update_remote(service_runtime &runtime, const function<void()> &desktop_callback, const function<void()> &language_callback, const function<void(bool)> &physical_mode_callback, const function<void(screenshot_target_t)> &screenshot_callback)
        {
            optional<remote_result_t> result;
            bool disconnected = false;
            {
                lock_guard lock(state_mutex);

                if(worker_error)
                {
                    rethrow_exception(worker_error);
                }

                result = exchange(remote_result, {});
                disconnected = exchange(remote_disconnected, false);
            }

            if(disconnected)
            {
                decoder.reset_state();
                runtime.reset_keyboard_state();
            }

            if(result)
            {
                apply_remote_result(runtime, *result, desktop_callback, language_callback, physical_mode_callback, screenshot_callback);
            }

            lock_guard lock(state_mutex);

            if((!remote_pending && !remote_result) && !remote_disconnected)
            {
                screen_helper_keyboard_sync_request_t request;
                request.window_id = runtime.get_current_window_id();
                request.runtime_physical = runtime.is_physical_mode() ? 1u : 0u;
                remote_request = request;
                remote_pending = true;
                remote_condition.notify_one();
            }
        }

        void apply_remote_result(service_runtime &runtime, const remote_result_t &result, const function<void()> &desktop_callback, const function<void()> &language_callback, const function<void(bool)> &physical_mode_callback, const function<void(screenshot_target_t)> &screenshot_callback)
        {
            const auto &response = result.response;

            if(response.body_reset != 0u)
            {
                body_reset_pending = true;
            }

            if((body_reset_pending && runtime.reset_body_center()) && runtime.reset_world_origin())
            {
                body_reset_pending = false;
                runtime.publish_tracking();
            }

            if((response.reset_decoder != 0u) || (response.reset_key_state != 0u))
            {
                decoder.reset_state();
            }

            if(response.reset_key_state != 0u)
            {
                runtime.reset_keyboard_state();
            }

            if(response.has_requested_physical != 0u)
            {
                bool enabled = response.requested_physical != 0u;
                runtime.set_physical_mode(enabled);

                if(physical_mode_callback)
                {
                    physical_mode_callback(enabled);
                }
            }

            bool current_window = runtime.get_current_window_id() == response.window_id;

            if(!current_window)
            {
                decoder.reset_state();
            }

            keyboard_lease_t focus{response.window_id, response.epoch, response.deadline};
            bool physical_mode = (response.physical_mode != 0u) && runtime.is_physical_mode();
            uint64_t now = GetTickCount64();

            for(const auto &encoded : result.packet_list)
            {
                auto packet = decode_remote_packet(encoded);

                if((encoded.flag_mask & screen_helper_keyboard_packet_t::FLAG_RELEASE_KEY_STATE) != 0u)
                {
                    runtime.release_key_state(keyboard_decoder::get_key_name(packet.key));
                    decoder.reset_state();
                    continue;
                }

                if(!current_window)
                {
                    if(!packet.down && ((encoded.flag_mask & screen_helper_keyboard_packet_t::FLAG_SHOULD_DELIVER) != 0u))
                    {
                        runtime.release_key_state(keyboard_decoder::get_key_name(packet.key));
                    }

                    continue;
                }

                if(packet.ime_switch)
                {
                    if((physical_mode && !packet.is_expired(now)) && packet.owner.is_same_input_context(focus))
                    {
                        if(packet.language_switch)
                        {
                            if(language_callback)
                            {
                                language_callback();
                            }
                        }
                        else
                        {
                            runtime.switch_ime();
                        }
                    }

                    continue;
                }

                if((encoded.flag_mask & screen_helper_keyboard_packet_t::FLAG_SHOULD_DELIVER) == 0u)
                {
                    if(!packet.is_deliverable(focus, physical_mode, now))
                    {
                        decoder.reset_state();
                    }

                    continue;
                }

                if(!packet.is_deliverable(focus, physical_mode, now) || (packet.down && (now >= focus.deadline)))
                {
                    continue;
                }

                u32string translated = decoder.decode_text(packet);

                if(packet.down)
                {
                    runtime.handle_key_input(keyboard_decoder::get_key_name(packet.key), packet.shift, packet.ctrl && !packet.alt_gr, translated, packet.alt && !packet.alt_gr, packet.win);
                }
                else
                {
                    runtime.handle_key_up(keyboard_decoder::get_key_name(packet.key), packet.shift, packet.ctrl && !packet.alt_gr, packet.alt && !packet.alt_gr, packet.win, packet.alt_tap);
                }
            }

            if(((response.screenshot_target != screenshot_target_t::none) && screenshot_callback) && ((current_window && physical_mode) && (now < focus.deadline)))
            {
                screenshot_callback(response.screenshot_target);
            }

            if((response.open_desktop != 0u) && desktop_callback)
            {
                desktop_callback();
            }
        }

        static bool enqueue(void *context, const keyboard_packet_t &packet)
        {
            auto self = static_cast<implementation *>(context);
            self->packet_queue.push_back(packet);
            return true;
        }

        static uint32_t get_physical_key(const KBDLLHOOKSTRUCT &event)
        {
            uint32_t key = static_cast<uint32_t>(event.vkCode);
            uint32_t scan = static_cast<uint32_t>(event.scanCode);
            bool extended = ((event.flags & LLKHF_EXTENDED) != 0u) || ((scan & SCAN_PREFIX_MASK) == EXTENDED_SCAN_PREFIX);

            if(((key == KEYBOARD_KEY_PAUSE) && extended) && ((scan & SCAN_CODE_MASK) == BREAK_SCAN_CODE))
            {
                return KEYBOARD_KEY_BREAK;
            }

            if(((key != KEYBOARD_KEY_SHIFT) && (key != KEYBOARD_KEY_CONTROL)) && (key != KEYBOARD_KEY_ALT))
            {
                return key;
            }

            scan &= SCAN_CODE_MASK;

            if(extended)
            {
                scan |= EXTENDED_SCAN_PREFIX;
            }

            uint32_t mapped = static_cast<uint32_t>(MapVirtualKeyW(scan, MAPVK_VSC_TO_VK_EX));
            bool shift = (key == KEYBOARD_KEY_SHIFT) && ((mapped == KEYBOARD_KEY_LEFT_SHIFT) || (mapped == KEYBOARD_KEY_RIGHT_SHIFT));
            bool control = (key == KEYBOARD_KEY_CONTROL) && ((mapped == KEYBOARD_KEY_LEFT_CONTROL) || (mapped == KEYBOARD_KEY_RIGHT_CONTROL));
            bool alt = (key == KEYBOARD_KEY_ALT) && ((mapped == KEYBOARD_KEY_LEFT_ALT) || (mapped == KEYBOARD_KEY_RIGHT_ALT));
            return ((shift || control) || alt) ? mapped : key;
        }

        static bool get_async_key_down(uint32_t key)
        {
            return (static_cast<uint32_t>(GetAsyncKeyState(static_cast<int32_t>(key))) & ASYNC_KEY_DOWN_MASK) != 0u;
        }

        bool get_key_down(uint32_t key, bool use_async_state) const
        {
            if(use_async_state && !policy.is_key_captured(key))
            {
                return get_async_key_down(key);
            }

            return (key_state[key] & KEY_DOWN_MASK) != 0u;
        }

        bool get_modifier_down(const modifier_key_t &modifier, bool use_async_state) const
        {
            bool generic_down = (!use_async_state || policy.is_key_captured(modifier.generic)) && get_key_down(modifier.generic, false);
            return generic_down || (get_key_down(modifier.left, use_async_state) || get_key_down(modifier.right, use_async_state));
        }

        void reconcile_key_state()
        {
            for(size_t index = 0u;index < key_state.size();index++)
            {
                uint32_t key = static_cast<uint32_t>(index);

                if(((key_state[index] & KEY_DOWN_MASK) != 0u) && (!policy.is_key_captured(key) && !get_async_key_down(key)))
                {
                    key_state[index] &= KEY_TOGGLE_MASK;
                    policy.forget_passed_key(key);
                }
            }
        }

        keyboard_packet_t make_packet(uint32_t key, uint32_t scan, bool down)
        {
            keyboard_packet_t result;
            result.key = key;
            result.scan = scan;
            result.down = down;

            if(result.is_ime_status())
            {
                return result;
            }

            if(static_cast<size_t>(key) >= key_state.size())
            {
                return result;
            }

            // The low-level hook receives the event before Windows updates the asynchronous key state.
            reconcile_key_state();
            uint32_t state_key = (key == KEYBOARD_KEY_BREAK) ? KEYBOARD_KEY_PAUSE : key;
            bool was_down = get_key_down(state_key, false);
            uint8_t toggle = static_cast<uint8_t>(key_state[state_key] & KEY_TOGGLE_MASK);
            key_state[state_key] = static_cast<uint8_t>(toggle | (down ? KEY_DOWN_MASK : uint8_t{0u}));
            // Pause and Break read the state of other keys. Keys captured by Engine use the hook's state.
            bool use_async_state = down && ((key == KEYBOARD_KEY_PAUSE) || (key == KEYBOARD_KEY_BREAK));
            result.repeat = down && was_down;
            result.shift = get_modifier_down(SHIFT_MODIFIER, use_async_state);
            result.ctrl = get_modifier_down(CONTROL_MODIFIER, use_async_state);
            result.alt = get_modifier_down(ALT_MODIFIER, use_async_state);
            result.win = get_key_down(KEYBOARD_KEY_LEFT_META, use_async_state) || get_key_down(KEYBOARD_KEY_RIGHT_META, use_async_state);
            result.alt_gr = result.ctrl && get_key_down(KEYBOARD_KEY_RIGHT_ALT, use_async_state);
            bool caps_shortcut = ((key == KEYBOARD_KEY_CAPS_LOCK) && policy.is_active(GetTickCount64())) && ((result.shift || result.ctrl) || (result.alt || result.win));

            if(((down && !was_down) && ((key == KEYBOARD_KEY_CAPS_LOCK) || (key == KEYBOARD_KEY_NUM_LOCK))) && !caps_shortcut)
            {
                key_state[key] ^= KEY_TOGGLE_MASK;
            }

            result.caps_lock = (key_state[KEYBOARD_KEY_CAPS_LOCK] & KEY_TOGGLE_MASK) != 0;
            result.num_lock = (key_state[KEYBOARD_KEY_NUM_LOCK] & KEY_TOGGLE_MASK) != 0;
            return result;
        }

        bool consume_lock_indicator_passthrough(const keyboard_packet_t &packet)
        {
            bool *passthrough_flag = nullptr;

            if(packet.key == KEYBOARD_KEY_CAPS_LOCK)
            {
                passthrough_flag = &caps_lock_passthrough;
            }
            else if(packet.key == KEYBOARD_KEY_NUM_LOCK)
            {
                passthrough_flag = &num_lock_passthrough;
            }
            else if(packet.key == KEYBOARD_KEY_SCROLL_LOCK)
            {
                passthrough_flag = &scroll_lock_passthrough;
            }
            else
            {
                return false;
            }

            if(packet.down)
            {
                if(!packet.repeat)
                {
                    *passthrough_flag = (!packet.shift && !packet.ctrl) && (!packet.alt && !packet.win);
                }

                return *passthrough_flag;
            }

            return exchange(*passthrough_flag, false);
        }

        static LRESULT CALLBACK handle_keyboard_hook(int32_t code, WPARAM message, LPARAM data)
        {
            auto self = current.load(memory_order_acquire);

            if((code == HC_ACTION) && (self != nullptr))
            {
                try
                {
                    const auto &event = *reinterpret_cast<const KBDLLHOOKSTRUCT *>(data);

                    if(((event.flags & LLKHF_INJECTED) != 0u) && (event.dwExtraInfo == desktop_keyboard_input::INJECTED_INPUT_MARKER))
                    {
                        return CallNextHookEx(nullptr, code, message, data);
                    }

                    lock_guard lock(self->state_mutex);
                    auto packet = self->make_packet(get_physical_key(event), event.scanCode, (message == WM_KEYDOWN) || (message == WM_SYSKEYDOWN));
                    bool suppressed = self->policy.filter(packet, GetTickCount64(), enqueue, self);
                    bool passthrough = self->consume_lock_indicator_passthrough(packet);

                    if(suppressed && !passthrough)
                    {
                        return SUPPRESSED_HOOK_RESULT;
                    }
                }
                catch(...)
                {
                    lock_guard lock(self->state_mutex);

                    if(!self->worker_error)
                    {
                        self->worker_error = current_exception();
                    }

                    self->policy.focus = keyboard_lease_t{};
                    self->policy.set_physical_mode(false);
                }
            }

            return CallNextHookEx(nullptr, code, message, data);
        }

        void initialize()
        {
            MSG message{};
            PeekMessageW(&message, nullptr, 0u, 0u, PM_NOREMOVE);

            for(size_t key = 0u;key < key_state.size();key++)
            {
                uint32_t code = static_cast<uint32_t>(key);

                auto modifier = find_if(MODIFIER_KEY_LIST.begin(), MODIFIER_KEY_LIST.end(), [code](const modifier_key_t &item)
                {
                    return (code == item.generic) || ((code == item.left) || (code == item.right));
                });

                if(((code == KEYBOARD_KEY_PAUSE) || (code == KEYBOARD_KEY_BREAK)) || ((modifier != MODIFIER_KEY_LIST.end()) && (code == modifier->generic)))
                {
                    continue;
                }

                bool physical_key = ((modifier != MODIFIER_KEY_LIST.end()) || (code == KEYBOARD_KEY_PRINT_SCREEN)) || (MapVirtualKeyW(code, MAPVK_VK_TO_VSC) != 0u);
                bool down = physical_key && get_async_key_down(code);
                key_state[key] = down ? KEY_DOWN_MASK : uint8_t{0u};
                policy.seed(code, down);
            }

            key_state[KEYBOARD_KEY_CAPS_LOCK] |= static_cast<uint8_t>(static_cast<uint16_t>(GetKeyState(VK_CAPITAL)) & static_cast<uint16_t>(KEY_TOGGLE_MASK));
            key_state[KEYBOARD_KEY_NUM_LOCK] |= static_cast<uint8_t>(static_cast<uint16_t>(GetKeyState(VK_NUMLOCK)) & static_cast<uint16_t>(KEY_TOGGLE_MASK));
            implementation *expected = nullptr;

            if(!current.compare_exchange_strong(expected, this, memory_order_acq_rel))
            {
                fail(error_key_t::keyboard_hook_unavailable);
            }

            hook = SetWindowsHookExW(WH_KEYBOARD_LL, handle_keyboard_hook, GetModuleHandleW(nullptr), 0u);

            if(hook == nullptr)
            {
                fail(error_key_t::keyboard_hook_unavailable);
            }
        }

        void release_hook() noexcept
        {
            if(hook != nullptr)
            {
                UnhookWindowsHookEx(hook);
                hook = nullptr;
            }

            implementation *expected = this;
            current.compare_exchange_strong(expected, nullptr, memory_order_acq_rel);
        }

        void run(stop_token stopping, promise<void> started)
        {
            bool ready = false;

            try
            {
                initialize();
                ready = true;
                started.set_value();

                while(!stopping.stop_requested())
                {
                    synchronize_local_desktop();

                    if(MsgWaitForMultipleObjectsEx(0u, nullptr, KEYBOARD_MESSAGE_WAIT_MILLISECOND, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_FAILED)
                    {
                        fail(error_key_t::keyboard_hook_unavailable);
                    }

                    MSG message{};

                    while(!stopping.stop_requested() && PeekMessageW(&message, nullptr, 0u, 0u, PM_REMOVE))
                    {
                        if(message.message == WM_QUIT)
                        {
                            fail(error_key_t::keyboard_hook_unavailable);
                        }

                        DispatchMessageW(&message);
                    }
                }
            }
            catch(...)
            {
                if(!ready)
                {
                    started.set_exception(current_exception());
                }
                else
                {
                    lock_guard lock(state_mutex);
                    worker_error = current_exception();
                }
            }

            lock_guard lock(state_mutex);
            policy.focus = keyboard_lease_t{};
            policy.set_physical_mode(false);
            release_hook();
        }

        void update(service_runtime &runtime, const function<void()> &desktop_callback, const function<void()> &language_callback, const function<void(bool)> &physical_mode_callback, const function<void(screenshot_target_t)> &screenshot_callback)
        {
            if(remote_mode)
            {
                update_remote(runtime, desktop_callback, language_callback, physical_mode_callback, screenshot_callback);
                return;
            }

            uint64_t next_window_id = runtime.get_current_window_id();
            bool runtime_physical = runtime.is_physical_mode();
            deque<keyboard_packet_t> pending;
            keyboard_lease_t focus;
            bool physical_mode = false;
            optional<bool> requested_physical;
            bool reset_decoder = false;
            bool context_changed = false;
            bool reset_key_state = false;
            bool open_desktop = false;
            auto screenshot_target = screenshot_target_t::none;
            uint64_t now = GetTickCount64();
            {
                lock_guard lock(state_mutex);

                if(worker_error)
                {
                    rethrow_exception(worker_error);
                }

                requested_physical = policy.synchronize_mode(runtime_physical);
                reset_key_state = exchange(local_reset_pending, false);

                if(policy.consume_body_reset_request())
                {
                    body_reset_pending = true;
                }

                open_desktop = policy.consume_desktop_request();
                bool lease_expired = (policy.focus.deadline != 0u) && (now >= policy.focus.deadline);

                if(next_window_id != window_id)
                {
                    window_id = next_window_id;
                    policy.focus.epoch++;
                }

                context_changed = epoch != policy.focus.epoch;
                reset_decoder = context_changed || lease_expired;
                epoch = policy.focus.epoch;

                if(context_changed)
                {
                    policy.reset_delivered_key();
                }

                focus = keyboard_lease_t{window_id, epoch, now + FOCUS_LEASE_MILLISECOND};
                policy.focus = focus;
                screenshot_target = policy.consume_screenshot_request(now);
                policy.listening = true;
                physical_mode = policy.physical;
                pending.swap(packet_queue);
            }

            if((body_reset_pending && runtime.reset_body_center()) && runtime.reset_world_origin())
            {
                body_reset_pending = false;
                runtime.publish_tracking();
            }

            if(reset_decoder || reset_key_state)
            {
                decoder.reset_state();
            }

            if(reset_key_state)
            {
                runtime.reset_keyboard_state();
            }

            if(requested_physical)
            {
                runtime.set_physical_mode(*requested_physical);

                if(physical_mode_callback)
                {
                    physical_mode_callback(*requested_physical);
                }
            }

            for(const auto &packet : pending)
            {
                if(packet.ime_switch)
                {
                    if((physical_mode && !packet.is_expired(now)) && packet.owner.is_same_input_context(focus))
                    {
                        if(packet.language_switch)
                        {
                            if(language_callback)
                            {
                                language_callback();
                            }
                        }
                        else
                        {
                            runtime.switch_ime();
                        }
                    }

                    continue;
                }

                if(!packet.is_deliverable(focus, physical_mode, now))
                {
                    bool delivered = false;

                    if(!packet.down)
                    {
                        lock_guard lock(state_mutex);
                        delivered = policy.is_key_delivered(packet.key);
                    }

                    if(!packet.down && !delivered)
                    {
                        runtime.release_key_state(keyboard_decoder::get_key_name(packet.key));
                    }

                    decoder.reset_state();
                    continue;
                }

                bool deliver = false;
                {
                    lock_guard lock(state_mutex);
                    deliver = policy.should_deliver_key(packet);
                }

                if(!deliver)
                {
                    continue;
                }

                u32string translated = decoder.decode_text(packet);

                if(packet.down)
                {
                    runtime.handle_key_input(keyboard_decoder::get_key_name(packet.key), packet.shift, packet.ctrl && !packet.alt_gr, translated, packet.alt && !packet.alt_gr, packet.win);
                }
                else
                {
                    runtime.handle_key_up(keyboard_decoder::get_key_name(packet.key), packet.shift, packet.ctrl && !packet.alt_gr, packet.alt && !packet.alt_gr, packet.win, packet.alt_tap);
                }
            }

            if(((screenshot_target != screenshot_target_t::none) && screenshot_callback) && (runtime.get_current_window_id() == focus.window_id))
            {
                screenshot_callback(screenshot_target);
            }

            if(open_desktop && desktop_callback)
            {
                desktop_callback();
            }
        }

    public:
        implementation()
        {
            if(screen_helper_client::get_configured())
            {
                remote_mode = true;
                remote_pipe_name = screen_helper_client::get_pipe_name() + L"-keyboard";

                worker = jthread([this](stop_token stopping)
                {
                    try
                    {
                        run_remote(stopping);
                    }
                    catch(...)
                    {
                        close_remote_pipe();
                        lock_guard lock(state_mutex);
                        worker_error = current_exception();
                    }
                });

                return;
            }

            promise<void> started;
            auto ready = started.get_future();
            worker = jthread([this, started = move(started)](stop_token stopping) mutable
            {
                run(stopping, move(started));
            });

            ready.get();
        }

        ~implementation()
        {
            if(worker.joinable())
            {
                worker.request_stop();
                worker.join();
            }

            close_remote_pipe();
        }
};

keyboard_broker::keyboard_broker() : state(make_unique<implementation>())
{
}

keyboard_broker::~keyboard_broker() = default;

void keyboard_broker::update(service_runtime &runtime)
{
    state->update(runtime, on_desktop_requested, on_language_requested, on_physical_mode_changed, on_screenshot_requested);
}