#include "screen_helper_server.h"
#include "screen_helper_protocol.h"
#include "desktop_pointer_input.h"
#include "screen_pointer.h"
#include "driver/keyboard/keyboard_policy.h"
#include "driver/process/stop_signal.h"
#include <Windows.h>
#include <Aclapi.h>
#include <Sddl.h>
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <limits>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <cwchar>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace std;
using Microsoft::WRL::ComPtr;

class screen_helper_server::implementation
{
    private:
        using handle_ptr = unique_ptr<void, decltype([](HANDLE value)
        {
            CloseHandle(value);
        })>;

        using desktop_ptr = unique_ptr<remove_pointer_t<HDESK>, decltype([](HDESK value)
        {
            CloseDesktop(value);
        })>;

        using security_ptr = unique_ptr<void, decltype([](void *value)
        {
            LocalFree(value);
        })>;

        struct output_t
        {
            screen_helper_screen_t info;
            ComPtr<IDXGIAdapter1> adapter;
            ComPtr<IDXGIOutput1> output;
            ComPtr<ID3D11Device> device;
            ComPtr<ID3D11DeviceContext> context;
            ComPtr<IDXGIOutputDuplication> duplication;
            ComPtr<ID3D11Texture2D> shared_texture;
            ComPtr<IDXGIKeyedMutex> keyed_mutex;
            handle_ptr shared_handle;
            vector<uint8_t> pixel_buffer;
            vector<uint8_t> pointer_buffer;
            screen_cursor_t cursor;
            uint32_t rotation = DXGI_MODE_ROTATION_IDENTITY;
            uint64_t revision = 0u;
            chrono::steady_clock::time_point capture_time{};
            uint64_t generation = 0u;
            int32_t error_code = 0;
            bool available = false;
            bool use_cpu_copy = false;
        };

        static constexpr uint32_t FIRST_ADAPTER_INDEX = 0u;
        static constexpr uint32_t FIRST_OUTPUT_INDEX = 0u;
        static constexpr uint32_t FRAME_WAIT_MILLISECOND = 0u;
        static constexpr chrono::seconds SCREEN_LIST_REFRESH_INTERVAL{1};
        static constexpr DWORD PIPE_IO_TIMEOUT_MILLISECOND = 2000u;
        static constexpr uint64_t PRODUCER_KEY = 0u;
        static constexpr uint64_t CONSUMER_KEY = 1u;
        static constexpr uint32_t TEXTURE_MIP_LEVEL_COUNT = 1u;
        static constexpr uint32_t TEXTURE_ARRAY_SIZE = 1u;
        static constexpr uint32_t TEXTURE_SAMPLE_COUNT = 1u;
        inline static atomic<uint64_t> NEXT_GENERATION{1u};
        wstring pipe_name;
        uint32_t expected_process_id;
        uint64_t expected_creation_time;
        handle_ptr engine_process;
        handle_ptr pipe;
        desktop_ptr desktop;
        wstring desktop_name;
        ComPtr<IDXGIFactory1> factory;
        vector<output_t> output_list;
        vector<screen_helper_screen_t> output_info_list;
        desktop_keyboard_input keyboard;
        unordered_map<wstring, vector<desktop_keyboard_stroke_t>> pending_release_map;
        desktop_pointer_input pointer_input;
        unordered_set<wstring> pointer_release_set;
        bool pointer_down = false;
        bool output_list_ready = false;
        chrono::steady_clock::time_point next_screen_list_refresh{};
        friend class screen_helper_desktop_probe;

        class keyboard_relay
        {
            private:
                struct modifier_key_t
                {
                    uint32_t generic;
                    uint32_t left;
                    uint32_t right;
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
                HANDLE engine_process = nullptr;
                uint32_t expected_process_id = 0u;
                uint64_t expected_creation_time = 0u;
                handle_ptr keyboard_pipe;
                handle_ptr worker_stop{CreateEventW(nullptr, TRUE, FALSE, nullptr)};
                mutex state_mutex;
                keyboard_policy policy;
                deque<keyboard_packet_t> packet_queue;
                array<uint8_t, KEYBOARD_STATE_SIZE> key_state{};
                uint64_t window_id = 0u;
                uint64_t epoch = 0u;
                HHOOK hook = nullptr;
                bool key_reset_pending = false;
                bool caps_lock_passthrough = false;
                bool num_lock_passthrough = false;
                bool scroll_lock_passthrough = false;
                desktop_ptr hook_desktop;
                wstring hook_desktop_name;
                jthread hook_worker;
                jthread pipe_worker;
                inline static atomic<keyboard_relay *> current = nullptr;
                friend class screen_helper_desktop_probe;

                static bool enqueue(void *context, const keyboard_packet_t &packet)
                {
                    auto self = static_cast<keyboard_relay *>(context);

                    if(self->packet_queue.size() >= screen_helper_keyboard_sync_response_t::MAXIMUM_PACKET_COUNT)
                    {
                        return false;
                    }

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

                void reset_desktop_key_state()
                {
                    lock_guard lock(state_mutex);
                    key_reset_pending = true;
                    key_state.fill(0u);
                    key_state[KEYBOARD_KEY_CAPS_LOCK] = static_cast<uint8_t>(static_cast<uint16_t>(GetKeyState(VK_CAPITAL)) & static_cast<uint16_t>(KEY_TOGGLE_MASK));
                    key_state[KEYBOARD_KEY_NUM_LOCK] = static_cast<uint8_t>(static_cast<uint16_t>(GetKeyState(VK_NUMLOCK)) & static_cast<uint16_t>(KEY_TOGGLE_MASK));
                    policy.reset_transient_key_state();
                    caps_lock_passthrough = false;
                    num_lock_passthrough = false;
                    scroll_lock_passthrough = false;

                    for(uint32_t key : {SHIFT_MODIFIER.left, SHIFT_MODIFIER.right, CONTROL_MODIFIER.left, CONTROL_MODIFIER.right, ALT_MODIFIER.left, ALT_MODIFIER.right, KEYBOARD_KEY_LEFT_META, KEYBOARD_KEY_RIGHT_META})
                    {
                        bool down = get_async_key_down(key);
                        key_state[key] = down ? KEY_DOWN_MASK : uint8_t{};
                        policy.seed(key, down, true);
                    }

                    packet_queue.clear();
                }

                keyboard_packet_t make_packet(uint32_t key, uint32_t scan, bool down)
                {
                    keyboard_packet_t result;
                    result.key = key;
                    result.scan = scan;
                    result.down = down;

                    if(result.is_ime_status() || (static_cast<size_t>(key) >= key_state.size()))
                    {
                        return result;
                    }

                    reconcile_key_state();
                    uint32_t state_key = (key == KEYBOARD_KEY_BREAK) ? KEYBOARD_KEY_PAUSE : key;
                    bool was_down = get_key_down(state_key, false);
                    uint8_t toggle = static_cast<uint8_t>(key_state[state_key] & KEY_TOGGLE_MASK);
                    key_state[state_key] = static_cast<uint8_t>(toggle | (down ? KEY_DOWN_MASK : uint8_t{0u}));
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
                            self->policy.focus = keyboard_lease_t{};
                            self->policy.set_physical_mode(false);
                        }
                    }

                    return CallNextHookEx(nullptr, code, message, data);
                }

                void synchronize_hook_desktop()
                {
                    desktop_ptr next(OpenInputDesktop(0u, FALSE, MAXIMUM_ALLOWED));

                    if(!next)
                    {
                        return;
                    }

                    auto name = get_desktop_name(next.get());

                    if(name.empty())
                    {
                        return;
                    }

                    bool same = hook_desktop && (CompareStringOrdinal(name.c_str(), -1, hook_desktop_name.c_str(), -1, TRUE) == CSTR_EQUAL);

                    if(same && (hook != nullptr))
                    {
                        return;
                    }

                    if(!same)
                    {
                        release_desktop_input();

                        if(!SetThreadDesktop(next.get()))
                        {
                            return;
                        }

                        hook_desktop = move(next);
                        hook_desktop_name = move(name);
                        reset_desktop_key_state();
                    }

                    hook = SetWindowsHookExW(WH_KEYBOARD_LL, handle_keyboard_hook, GetModuleHandleW(nullptr), 0u);
                }

                void release_desktop_input()
                {
                    if(hook != nullptr)
                    {
                        UnhookWindowsHookEx(hook);
                        hook = nullptr;
                    }
                }

                void run_hook(stop_token stopping)
                {
                    MSG message{};
                    PeekMessageW(&message, nullptr, 0u, 0u, PM_NOREMOVE);
                    keyboard_relay *expected = nullptr;

                    if(!current.compare_exchange_strong(expected, this, memory_order_acq_rel))
                    {
                        return;
                    }

                    stop_callback cancel(stopping, [this]()
                    {
                        SetEvent(worker_stop.get());
                    });

                    HANDLE handle_list[]{worker_stop.get(), engine_process};

                    while(!stopping.stop_requested() && !stop_signal::get_instance().is_requested())
                    {
                        synchronize_hook_desktop();
                        DWORD result = MsgWaitForMultipleObjectsEx(static_cast<DWORD>(size(handle_list)), handle_list, KEYBOARD_MESSAGE_WAIT_MILLISECOND, QS_ALLINPUT, MWMO_INPUTAVAILABLE);

                        if((result == WAIT_FAILED) || (result < size(handle_list)))
                        {
                            break;
                        }

                        while(!stopping.stop_requested() && PeekMessageW(&message, nullptr, 0u, 0u, PM_REMOVE))
                        {
                            DispatchMessageW(&message);
                        }
                    }

                    release_desktop_input();
                    keyboard_relay *owned = this;
                    current.compare_exchange_strong(owned, nullptr, memory_order_acq_rel);
                }

                bool authenticate_keyboard_pipe() const
                {
                    ULONG process_id = 0u;

                    if(!GetNamedPipeClientProcessId(keyboard_pipe.get(), &process_id) || (process_id != expected_process_id))
                    {
                        return false;
                    }

                    handle_ptr client(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, process_id));
                    return (client && (get_creation_time(client.get()) == expected_creation_time)) && (WaitForSingleObject(client.get(), 0u) == WAIT_TIMEOUT);
                }

                bool connect_keyboard_pipe()
                {
                    return connect_overlapped_pipe(keyboard_pipe.get(), engine_process, worker_stop.get());
                }

                bool write_keyboard_response(const void *buffer, size_t size) const
                {
                    return transfer_exact(keyboard_pipe.get(), static_cast<const uint8_t *>(buffer), size, WriteFile, engine_process, worker_stop.get(), PIPE_IO_TIMEOUT_MILLISECOND);
                }

                static uint32_t encode_packet_flags(const keyboard_packet_t &packet, bool should_deliver, bool release_key_state)
                {
                    uint32_t mask = 0u;
                    mask |= packet.down ? screen_helper_keyboard_packet_t::FLAG_DOWN : 0u;
                    mask |= packet.repeat ? screen_helper_keyboard_packet_t::FLAG_REPEAT : 0u;
                    mask |= packet.ime_switch ? screen_helper_keyboard_packet_t::FLAG_IME_SWITCH : 0u;
                    mask |= packet.language_switch ? screen_helper_keyboard_packet_t::FLAG_LANGUAGE_SWITCH : 0u;
                    mask |= packet.shift ? screen_helper_keyboard_packet_t::FLAG_SHIFT : 0u;
                    mask |= packet.ctrl ? screen_helper_keyboard_packet_t::FLAG_CTRL : 0u;
                    mask |= packet.alt ? screen_helper_keyboard_packet_t::FLAG_ALT : 0u;
                    mask |= packet.win ? screen_helper_keyboard_packet_t::FLAG_WIN : 0u;
                    mask |= packet.alt_gr ? screen_helper_keyboard_packet_t::FLAG_ALT_GR : 0u;
                    mask |= packet.alt_tap ? screen_helper_keyboard_packet_t::FLAG_ALT_TAP : 0u;
                    mask |= packet.caps_lock ? screen_helper_keyboard_packet_t::FLAG_CAPS_LOCK : 0u;
                    mask |= packet.num_lock ? screen_helper_keyboard_packet_t::FLAG_NUM_LOCK : 0u;
                    mask |= should_deliver ? screen_helper_keyboard_packet_t::FLAG_SHOULD_DELIVER : 0u;
                    mask |= release_key_state ? screen_helper_keyboard_packet_t::FLAG_RELEASE_KEY_STATE : 0u;
                    return mask;
                }

                bool handle_sync(const screen_helper_keyboard_sync_request_t &request)
                {
                    uint64_t now = GetTickCount64();
                    screen_helper_keyboard_sync_response_t response;
                    vector<screen_helper_keyboard_packet_t> encoded_list;
                    {
                        lock_guard lock(state_mutex);
                        auto requested_physical = policy.synchronize_mode(request.runtime_physical != 0u);
                        bool body_reset = policy.consume_body_reset_request();
                        bool open_desktop = policy.consume_desktop_request();
                        bool lease_expired = (policy.focus.deadline != 0u) && (now >= policy.focus.deadline);

                        if(request.window_id != window_id)
                        {
                            window_id = request.window_id;
                            policy.focus.epoch++;
                        }

                        bool context_changed = epoch != policy.focus.epoch;
                        bool reset_decoder = context_changed || lease_expired;
                        epoch = policy.focus.epoch;

                        if(context_changed)
                        {
                            policy.reset_delivered_key();
                        }

                        keyboard_lease_t focus{window_id, epoch, now + FOCUS_LEASE_MILLISECOND};
                        policy.focus = focus;
                        auto screenshot_target = policy.consume_screenshot_request(now);
                        policy.listening = true;
                        bool physical_mode = policy.physical;
                        deque<keyboard_packet_t> pending;
                        pending.swap(packet_queue);
                        response.window_id = focus.window_id;
                        response.epoch = focus.epoch;
                        response.deadline = focus.deadline;
                        response.physical_mode = physical_mode ? 1u : 0u;
                        response.has_requested_physical = requested_physical.has_value() ? 1u : 0u;
                        response.requested_physical = requested_physical.value_or(false) ? 1u : 0u;
                        response.body_reset = body_reset ? 1u : 0u;
                        response.open_desktop = open_desktop ? 1u : 0u;
                        response.screenshot_target = screenshot_target;
                        response.reset_decoder = reset_decoder ? 1u : 0u;
                        response.reset_key_state = exchange(key_reset_pending, false) ? 1u : 0u;
                        response.shortcut_only = 0u;
                        encoded_list.reserve(pending.size());

                        for(const auto &packet : pending)
                        {
                            bool should_deliver = false;
                            bool release_key_state = false;

                            if(!packet.ime_switch)
                            {
                                if(!packet.is_deliverable(focus, physical_mode, now))
                                {
                                    release_key_state = !packet.down && !policy.is_key_delivered(packet.key);
                                }
                                else
                                {
                                    should_deliver = policy.should_deliver_key(packet);
                                }
                            }

                            encoded_list.push_back({packet.owner.window_id, packet.owner.epoch, packet.owner.deadline, packet.captured, packet.key, packet.scan, encode_packet_flags(packet, should_deliver, release_key_state), 0u});
                        }

                        response.packet_count = static_cast<uint32_t>(encoded_list.size());
                    }

                    return write_keyboard_response(&response, sizeof(response)) && (encoded_list.empty() || write_keyboard_response(encoded_list.data(), encoded_list.size() * sizeof(screen_helper_keyboard_packet_t)));
                }

                void run_pipe(stop_token stopping)
                {
                    stop_callback cancel(stopping, [this]()
                    {
                        SetEvent(worker_stop.get());
                    });

                    while(!stopping.stop_requested() && (!stop_signal::get_instance().is_requested() && (WaitForSingleObject(engine_process, 0u) == WAIT_TIMEOUT)))
                    {
                        if(!connect_keyboard_pipe())
                        {
                            break;
                        }

                        if(!authenticate_keyboard_pipe())
                        {
                            DisconnectNamedPipe(keyboard_pipe.get());
                            continue;
                        }

                        while(!stopping.stop_requested())
                        {
                            screen_helper_keyboard_sync_request_t request;

                            if(!transfer_exact(keyboard_pipe.get(), reinterpret_cast<uint8_t *>(&request), sizeof(request), ReadFile, engine_process, worker_stop.get(), INFINITE))
                            {
                                break;
                            }

                            if(((request.magic != screen_helper_request_t::MAGIC) || (request.version != screen_helper_request_t::VERSION)) || (request.runtime_physical > 1u))
                            {
                                break;
                            }

                            if(!handle_sync(request))
                            {
                                break;
                            }
                        }
                        {
                            lock_guard lock(state_mutex);
                            policy.focus = keyboard_lease_t{};
                            policy.reset_synchronized_mode();
                            policy.listening = false;
                            policy.reset_transient_key_state();
                            caps_lock_passthrough = false;
                            num_lock_passthrough = false;
                            scroll_lock_passthrough = false;
                            key_reset_pending = true;
                            packet_queue.clear();
                        }

                        DisconnectNamedPipe(keyboard_pipe.get());
                    }
                }

            public:
                keyboard_relay(const wstring &base_pipe_name, HANDLE process_handle, uint32_t process_id, uint64_t creation_time) : engine_process(process_handle), expected_process_id(process_id), expected_creation_time(creation_time)
                {
                    auto descriptor = create_pipe_security(engine_process);

                    if(!descriptor)
                    {
                        return;
                    }

                    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), descriptor.get(), FALSE};
                    wstring keyboard_pipe_name = base_pipe_name + L"-keyboard";
                    HANDLE value = CreateNamedPipeW(keyboard_pipe_name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, ((PIPE_TYPE_BYTE | PIPE_READMODE_BYTE) | PIPE_WAIT) | PIPE_REJECT_REMOTE_CLIENTS, 1u, 65536u, 65536u, 0u, &security);

                    if(value == INVALID_HANDLE_VALUE)
                    {
                        return;
                    }

                    keyboard_pipe.reset(value);

                    if(!worker_stop)
                    {
                        return;
                    }

                    hook_worker = jthread([this](stop_token stopping)
                    {
                        try
                        {
                            run_hook(stopping);
                        }
                        catch(...)
                        {
                            release_desktop_input();
                            current.store(nullptr, memory_order_release);
                        }
                    });

                    pipe_worker = jthread([this](stop_token stopping)
                    {
                        try
                        {
                            run_pipe(stopping);
                        }
                        catch(...)
                        {
                            DisconnectNamedPipe(keyboard_pipe.get());
                            lock_guard lock(state_mutex);
                            policy.focus = {};
                            policy.reset_synchronized_mode();
                            policy.listening = false;
                            policy.reset_transient_key_state();
                            caps_lock_passthrough = false;
                            num_lock_passthrough = false;
                            scroll_lock_passthrough = false;
                            packet_queue.clear();
                        }
                    });
                }

                ~keyboard_relay()
                {
                    hook_worker.request_stop();
                    pipe_worker.request_stop();
                }
        };

        unique_ptr<keyboard_relay> relay;

        static uint64_t get_creation_time(HANDLE process)
        {
            FILETIME created{};
            FILETIME exited{};
            FILETIME kernel{};
            FILETIME user{};

            if(!GetProcessTimes(process, &created, &exited, &kernel, &user))
            {
                return 0u;
            }

            return (static_cast<uint64_t>(created.dwHighDateTime) << 32u) | static_cast<uint64_t>(created.dwLowDateTime);
        }

        static security_ptr create_pipe_security(HANDLE process)
        {
            HANDLE raw_token = nullptr;

            if(!OpenProcessToken(process, TOKEN_QUERY, &raw_token))
            {
                return {};
            }

            handle_ptr token(raw_token);
            DWORD extent = 0u;
            GetTokenInformation(token.get(), TokenLogonSid, nullptr, 0u, &extent);

            if(extent == 0u)
            {
                return {};
            }

            vector<uint8_t> buffer(extent);

            if(!GetTokenInformation(token.get(), TokenLogonSid, buffer.data(), extent, &extent))
            {
                return {};
            }

            const auto *group = reinterpret_cast<const TOKEN_GROUPS *>(buffer.data());

            if(group->GroupCount != 1u)
            {
                return {};
            }

            LPWSTR sid = nullptr;

            if(!ConvertSidToStringSidW(group->Groups[0u].Sid, &sid))
            {
                return {};
            }

            security_ptr sid_storage(sid);
            auto policy = (wstring(L"D:P(A;;GA;;;SY)(A;;GRGW;;;") + sid) + L")";
            PSECURITY_DESCRIPTOR descriptor = nullptr;

            if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(policy.c_str(), SDDL_REVISION_1, &descriptor, nullptr))
            {
                return {};
            }

            return security_ptr(descriptor);
        }

        template <typename byte_type, typename transfer_type>
        static bool transfer_exact(HANDLE pipe_handle, byte_type *next, size_t size, transfer_type transfer, HANDLE process, HANDLE cancel, DWORD timeout)
        {
            handle_ptr ready(CreateEventW(nullptr, TRUE, FALSE, nullptr));

            if(!ready)
            {
                return false;
            }

            while(size != 0u)
            {
                OVERLAPPED operation{};
                operation.hEvent = ready.get();
                DWORD requested = static_cast<DWORD>(min(size, static_cast<size_t>(numeric_limits<DWORD>::max())));
                ResetEvent(ready.get());
                BOOL completed = transfer(pipe_handle, next, requested, nullptr, &operation);

                if(!completed && (GetLastError() != ERROR_IO_PENDING))
                {
                    return false;
                }

                DWORD transferred = 0u;

                if((!completed && !stop_signal::get_instance().wait_for_event(ready.get(), process, cancel, static_cast<uint32_t>(timeout))) || !GetOverlappedResult(pipe_handle, &operation, &transferred, FALSE))
                {
                    CancelIoEx(pipe_handle, &operation);
                    GetOverlappedResult(pipe_handle, &operation, &transferred, TRUE);
                    return false;
                }

                if(transferred == 0u)
                {
                    return false;
                }

                next += transferred;
                size -= transferred;
                timeout = PIPE_IO_TIMEOUT_MILLISECOND;
            }

            return true;
        }

        bool read_exact(HANDLE pipe_handle, void *buffer, size_t size, DWORD timeout = PIPE_IO_TIMEOUT_MILLISECOND) const
        {
            return transfer_exact(pipe_handle, static_cast<uint8_t *>(buffer), size, ReadFile, engine_process.get(), nullptr, timeout);
        }

        bool write_exact(HANDLE pipe_handle, const void *buffer, size_t size) const
        {
            return transfer_exact(pipe_handle, static_cast<const uint8_t *>(buffer), size, WriteFile, engine_process.get(), nullptr, PIPE_IO_TIMEOUT_MILLISECOND);
        }

        static bool connect_overlapped_pipe(HANDLE pipe_handle, HANDLE process, HANDLE cancel)
        {
            OVERLAPPED operation{};
            handle_ptr ready(CreateEventW(nullptr, TRUE, FALSE, nullptr));

            if(!ready)
            {
                return false;
            }

            operation.hEvent = ready.get();

            for(;;)
            {
                ResetEvent(ready.get());
                BOOL connected = ConnectNamedPipe(pipe_handle, &operation);
                DWORD error = connected ? ERROR_SUCCESS : GetLastError();

                if(connected || (error == ERROR_PIPE_CONNECTED))
                {
                    return true;
                }

                if(error == ERROR_IO_PENDING)
                {
                    DWORD transferred = 0u;

                    if(!stop_signal::get_instance().wait_for_event(ready.get(), process, cancel, INFINITE))
                    {
                        CancelIoEx(pipe_handle, &operation);
                        GetOverlappedResult(pipe_handle, &operation, &transferred, TRUE);
                        return false;
                    }

                    if(GetOverlappedResult(pipe_handle, &operation, &transferred, FALSE))
                    {
                        return true;
                    }

                    error = GetLastError();
                }

                if((error != ERROR_NO_DATA) && (error != ERROR_BROKEN_PIPE))
                {
                    return false;
                }

                DisconnectNamedPipe(pipe_handle);
            }
        }

        bool authenticate_pipe() const
        {
            ULONG process_id = 0u;

            if(!GetNamedPipeClientProcessId(pipe.get(), &process_id) || (process_id != expected_process_id))
            {
                return false;
            }

            handle_ptr client(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, process_id));
            return (client && (get_creation_time(client.get()) == expected_creation_time)) && (WaitForSingleObject(client.get(), 0u) == WAIT_TIMEOUT);
        }

        static wstring get_desktop_name(HDESK value)
        {
            DWORD extent = 0u;
            GetUserObjectInformationW(value, UOI_NAME, nullptr, 0u, &extent);

            if(extent == 0u)
            {
                return {};
            }

            wstring result(extent / sizeof(wchar_t), L'\0');

            if(!GetUserObjectInformationW(value, UOI_NAME, result.data(), extent, &extent))
            {
                return {};
            }

            result.resize(wcslen(result.c_str()));
            return result;
        }

        bool restore_desktop_key_state()
        {
            auto found = pending_release_map.find(desktop_name);

            if(found == pending_release_map.end())
            {
                return true;
            }

            if(!keyboard.release_stroke_list(found->second))
            {
                return false;
            }

            pending_release_map.erase(found);
            return true;
        }

        void release_desktop_pointer()
        {
            if(exchange(pointer_down, false))
            {
                pointer_release_set.insert(desktop_name);
            }
        }

        bool restore_desktop_pointer()
        {
            if(!pointer_release_set.contains(desktop_name))
            {
                return true;
            }

            if(!pointer_input.release_pointer())
            {
                return false;
            }

            pointer_release_set.erase(desktop_name);
            return true;
        }

        bool ensure_desktop()
        {
            desktop_ptr next(OpenInputDesktop(0u, FALSE, MAXIMUM_ALLOWED));

            if(!next)
            {
                return false;
            }

            auto name = get_desktop_name(next.get());

            if(name.empty())
            {
                return false;
            }

            if(desktop && (CompareStringOrdinal(name.c_str(), -1, desktop_name.c_str(), -1, TRUE) == CSTR_EQUAL))
            {
                return true;
            }

            release_desktop_pointer();
            restore_desktop_pointer();
            auto held_list = keyboard.take_held_key_list();
            keyboard.release_stroke_list(held_list);

            if(!held_list.empty() && !desktop_name.empty())
            {
                auto &saved = pending_release_map[desktop_name];
                saved.insert(saved.end(), held_list.begin(), held_list.end());
            }

            if(!SetThreadDesktop(next.get()))
            {
                return false;
            }

            desktop = move(next);
            desktop_name = move(name);
            output_list_ready = false;
            keyboard.release_stroke_list(held_list);
            restore_desktop_key_state();
            return true;
        }

        bool ensure_output_list()
        {
            if(!ensure_desktop())
            {
                return false;
            }

            if(!output_list_ready || !factory->IsCurrent())
            {
                output_list_ready = create_output_list();
            }

            return output_list_ready;
        }

        static bool encode_name(const wchar_t *source, array<char32_t, 32u> &target)
        {
            size_t index = 0u;

            while((source[index] != L'\0') && ((index + 1u) < target.size()))
            {
                target[index] = static_cast<char32_t>(source[index]);
                index++;
            }

            target[index] = U'\0';
            return true;
        }

        bool create_output_list()
        {
            output_list.clear();
            factory.Reset();
            HRESULT result = CreateDXGIFactory1(IID_PPV_ARGS(&factory));

            if(FAILED(result))
            {
                return false;
            }

            for(uint32_t adapter_index = FIRST_ADAPTER_INDEX;;adapter_index++)
            {
                ComPtr<IDXGIAdapter1> adapter;
                result = factory->EnumAdapters1(adapter_index, (&adapter));

                if(result == DXGI_ERROR_NOT_FOUND)
                {
                    break;
                }

                if(FAILED(result))
                {
                    return false;
                }

                for(uint32_t output_index = FIRST_OUTPUT_INDEX;;output_index++)
                {
                    ComPtr<IDXGIOutput> output;
                    result = adapter->EnumOutputs(output_index, (&output));

                    if(result == DXGI_ERROR_NOT_FOUND)
                    {
                        break;
                    }

                    if(FAILED(result))
                    {
                        return false;
                    }

                    DXGI_OUTPUT_DESC description{};

                    if(FAILED(output->GetDesc(&description)) || !description.AttachedToDesktop)
                    {
                        continue;
                    }

                    ComPtr<IDXGIOutput1> output1;
                    result = output.As(&output1);
                    output_t item;
                    item.info.screen_id = output_list.size();
                    item.info.width = static_cast<uint64_t>(description.DesktopCoordinates.right - description.DesktopCoordinates.left);
                    item.info.height = static_cast<uint64_t>(description.DesktopCoordinates.bottom - description.DesktopCoordinates.top);
                    item.info.left = description.DesktopCoordinates.left;
                    item.info.top = description.DesktopCoordinates.top;
                    encode_name(description.DeviceName, item.info.name);
                    item.adapter = adapter;
                    item.output = move(output1);
                    item.error_code = static_cast<int32_t>(result);
                    output_list.push_back(move(item));
                }
            }

            output_info_list.clear();
            output_info_list.reserve(output_list.size());

            for(const auto &output : output_list)
            {
                output_info_list.push_back(output.info);
            }

            return true;
        }

        static void reset_output(output_t &item, int32_t error)
        {
            item.duplication.Reset();
            item.shared_handle.reset();
            item.shared_texture.Reset();
            item.keyed_mutex.Reset();
            item.pixel_buffer.clear();
            item.pointer_buffer.clear();
            item.cursor = {};
            item.available = false;
            item.error_code = error;
            item.generation = NEXT_GENERATION.fetch_add(1u);
            bool removed = ((error == DXGI_ERROR_DEVICE_REMOVED) || (error == DXGI_ERROR_DEVICE_RESET)) || ((error == DXGI_ERROR_DEVICE_HUNG) || (error == DXGI_ERROR_DRIVER_INTERNAL_ERROR));

            if(removed || (item.device && FAILED(item.device->GetDeviceRemovedReason())))
            {
                item.context.Reset();
                item.device.Reset();
            }
        }

        static int32_t prepare_output(output_t &item)
        {
            if(!item.output)
            {
                return static_cast<int32_t>(E_NOINTERFACE);
            }

            if(!item.device)
            {
                D3D_FEATURE_LEVEL level{};
                HRESULT result = D3D11CreateDevice(item.adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0u, D3D11_SDK_VERSION, (&item.device), &level, (&item.context));

                if(FAILED(result))
                {
                    return static_cast<int32_t>(result);
                }
            }

            if(!item.duplication)
            {
                HRESULT result = item.output->DuplicateOutput(item.device.Get(), (&item.duplication));

                if(FAILED(result))
                {
                    return static_cast<int32_t>(result);
                }

                DXGI_OUTDUPL_DESC description{};
                item.duplication->GetDesc(&description);
                item.rotation = description.Rotation;
            }

            return static_cast<int32_t>(S_OK);
        }

        static int32_t prepare_texture(output_t &item, ID3D11Texture2D *source)
        {
            D3D11_TEXTURE2D_DESC source_description{};
            source->GetDesc(&source_description);

            if(item.shared_texture)
            {
                D3D11_TEXTURE2D_DESC current{};
                item.shared_texture->GetDesc(&current);

                if(((current.Width == source_description.Width) && (current.Height == source_description.Height)) && (current.Format == source_description.Format))
                {
                    return static_cast<int32_t>(S_OK);
                }
            }

            D3D11_TEXTURE2D_DESC shared{};
            shared.Width = source_description.Width;
            shared.Height = source_description.Height;
            shared.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
            shared.ArraySize = TEXTURE_ARRAY_SIZE;
            shared.Format = source_description.Format;
            shared.SampleDesc.Count = TEXTURE_SAMPLE_COUNT;
            shared.Usage = D3D11_USAGE_DEFAULT;
            shared.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            shared.MiscFlags = D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;

            if(item.use_cpu_copy)
            {
                shared.Usage = D3D11_USAGE_STAGING;
                shared.BindFlags = 0u;
                shared.MiscFlags = 0u;
                shared.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            }

            ComPtr<ID3D11Texture2D> texture;
            HRESULT result = item.device->CreateTexture2D(&shared, nullptr, (&texture));

            if(FAILED(result))
            {
                return static_cast<int32_t>(result);
            }

            ComPtr<IDXGIKeyedMutex> mutex;

            if(!item.use_cpu_copy)
            {
                result = texture.As(&mutex);

                if(FAILED(result))
                {
                    return static_cast<int32_t>(result);
                }
            }

            item.shared_texture = move(texture);
            item.shared_handle.reset();
            item.keyed_mutex = move(mutex);
            item.generation = NEXT_GENERATION.fetch_add(1u);
            item.revision = 0u;
            return static_cast<int32_t>(S_OK);
        }

        static HRESULT copy_desktop_texture(output_t &item, ID3D11Texture2D *source)
        {
            if(!item.use_cpu_copy)
            {
                HRESULT result = item.keyed_mutex->AcquireSync(PRODUCER_KEY, 0u);

                if(result != S_OK)
                {
                    return result;
                }

                item.context->CopyResource(item.shared_texture.Get(), source);
                item.context->Flush();
                return item.keyed_mutex->ReleaseSync(CONSUMER_KEY);
            }

            D3D11_TEXTURE2D_DESC description{};
            source->GetDesc(&description);

            if(((description.Width > screen_helper_request_t::MAXIMUM_CPU_TEXTURE_DIMENSION) || (description.Height > screen_helper_request_t::MAXIMUM_CPU_TEXTURE_DIMENSION)) || (description.Format != DXGI_FORMAT_B8G8R8A8_UNORM))
            {
                return E_INVALIDARG;
            }

            size_t row_size = static_cast<size_t>(description.Width) * static_cast<size_t>(screen_helper_request_t::PIXEL_BYTE_COUNT);
            item.pixel_buffer.resize(row_size * static_cast<size_t>(description.Height));
            item.context->CopyResource(item.shared_texture.Get(), source);
            D3D11_MAPPED_SUBRESOURCE mapped{};
            HRESULT result = item.context->Map(item.shared_texture.Get(), 0u, D3D11_MAP_READ, 0u, &mapped);

            if(result == S_OK)
            {
                auto *data = static_cast<const uint8_t *>(mapped.pData);

                for(size_t row = 0u;row < static_cast<size_t>(description.Height);row++)
                {
                    memcpy(item.pixel_buffer.data() + (row * row_size), data + (row * static_cast<size_t>(mapped.RowPitch)), row_size);
                }

                item.context->Unmap(item.shared_texture.Get(), 0u);
            }

            return result;
        }

        int32_t update_frame(output_t &item)
        {
            int32_t prepared = prepare_output(item);

            if(prepared != S_OK)
            {
                reset_output(item, prepared);
                return prepared;
            }

            DXGI_OUTDUPL_FRAME_INFO info{};
            ComPtr<IDXGIResource> resource;
            HRESULT result = item.duplication->AcquireNextFrame(FRAME_WAIT_MILLISECOND, &info, (&resource));

            if(result == DXGI_ERROR_WAIT_TIMEOUT)
            {
                return static_cast<int32_t>(S_OK);
            }

            if(FAILED(result))
            {
                reset_output(item, static_cast<int32_t>(result));

                if(result == DXGI_ERROR_ACCESS_LOST)
                {
                    output_list_ready = false;
                }

                return static_cast<int32_t>(result);
            }

            int32_t update_result = static_cast<int32_t>(S_OK);

            try
            {
                screen_pointer::read_capture(item.duplication.Get(), item.cursor, item.pointer_buffer, info.LastMouseUpdateTime.QuadPart != 0, info.PointerPosition.Visible != FALSE, static_cast<int32_t>(info.PointerPosition.Position.x), static_cast<int32_t>(info.PointerPosition.Position.y), info.PointerShapeBufferSize);

                if((item.cursor.visible || (info.LastPresentTime.QuadPart != 0)) || !item.available)
                {
                    item.cursor.embedded = !item.cursor.visible && screen_pointer::is_cursor_embedded(static_cast<int32_t>(item.info.left), static_cast<int32_t>(item.info.top), static_cast<size_t>(item.info.width), static_cast<size_t>(item.info.height));
                }

                if((info.LastPresentTime.QuadPart != 0) || !item.available)
                {
                    ComPtr<ID3D11Texture2D> source;

                    if(!resource || FAILED(resource.As(&source)))
                    {
                        update_result = static_cast<int32_t>(E_NOINTERFACE);
                    }
                    else
                    {
                        update_result = prepare_texture(item, source.Get());

                        if(update_result == S_OK)
                        {
                            result = copy_desktop_texture(item, source.Get());

                            if(result == S_OK)
                            {
                                item.revision++;
                                item.capture_time = chrono::steady_clock::now();
                                item.available = true;
                                item.error_code = 0;
                            }

                            update_result = static_cast<int32_t>(result);
                        }
                    }
                }
            }
            catch(...)
            {
                item.duplication->ReleaseFrame();
                throw;
            }

            result = item.duplication->ReleaseFrame();

            if(result == DXGI_ERROR_ACCESS_LOST)
            {
                output_list_ready = false;
            }

            if((update_result == S_OK) && FAILED(result))
            {
                update_result = static_cast<int32_t>(result);
            }

            if((update_result != S_OK) && (update_result != WAIT_TIMEOUT))
            {
                reset_output(item, update_result);
            }

            return update_result;
        }

        uint64_t duplicate_shared_handle(output_t &item)
        {
            if(!item.shared_texture)
            {
                return 0u;
            }

            if(!item.shared_handle)
            {
                ComPtr<IDXGIResource1> resource;

                if(FAILED(item.shared_texture.As(&resource)))
                {
                    return 0u;
                }

                HANDLE local = nullptr;

                if(FAILED(resource->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &local)))
                {
                    return 0u;
                }

                item.shared_handle.reset(local);
            }

            HANDLE target = nullptr;

            if(!DuplicateHandle(GetCurrentProcess(), item.shared_handle.get(), engine_process.get(), &target, 0u, FALSE, DUPLICATE_SAME_ACCESS))
            {
                return 0u;
            }

            return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(target));
        }

        void close_engine_handle(uint64_t value) const
        {
            if(value != 0u)
            {
                HANDLE target = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(value));
                DuplicateHandle(engine_process.get(), target, nullptr, nullptr, 0u, FALSE, DUPLICATE_CLOSE_SOURCE);
            }
        }

        int32_t inject_pointer(uint64_t screen_id, const screen_helper_pointer_t &payload)
        {
            if(payload.action == screen_helper_pointer_action_t::release)
            {
                release_desktop_pointer();
                return restore_desktop_pointer() ? static_cast<int32_t>(S_OK) : static_cast<int32_t>(E_FAIL);
            }

            if(!ensure_output_list())
            {
                if(payload.action == screen_helper_pointer_action_t::up)
                {
                    release_desktop_pointer();
                    return restore_desktop_pointer() ? static_cast<int32_t>(S_OK) : static_cast<int32_t>(E_FAIL);
                }

                return static_cast<int32_t>(E_FAIL);
            }

            if(!restore_desktop_pointer())
            {
                return static_cast<int32_t>(E_FAIL);
            }

            string_view action;
            bool horizontal_scroll = false;

            switch(payload.action)
            {
                case screen_helper_pointer_action_t::move:
                {
                    action = "move";
                    break;
                }

                case screen_helper_pointer_action_t::down:
                {
                    action = "down";
                    break;
                }

                case screen_helper_pointer_action_t::up:
                {
                    action = "up";
                    break;
                }

                case screen_helper_pointer_action_t::scroll_vertical:
                {
                    action = "scroll";
                    horizontal_scroll = false;
                    break;
                }

                case screen_helper_pointer_action_t::scroll_horizontal:
                {
                    action = "scroll";
                    horizontal_scroll = true;
                    break;
                }

                default:
                {
                    return static_cast<int32_t>(E_INVALIDARG);
                }
            }

            if(screen_id >= output_info_list.size())
            {
                if(action == "up")
                {
                    release_desktop_pointer();
                    return restore_desktop_pointer() ? static_cast<int32_t>(S_OK) : static_cast<int32_t>(E_FAIL);
                }

                return static_cast<int32_t>(E_INVALIDARG);
            }

            auto make_screen_info = [](const screen_helper_screen_t &source)
            {
                return screen_info_t{source.screen_id, {}, static_cast<size_t>(source.width), static_cast<size_t>(source.height), static_cast<int32_t>(source.left), static_cast<int32_t>(source.top)};
            };

            if((action == "up") && !pointer_down)
            {
                return static_cast<int32_t>(S_OK);
            }

            bool injected = pointer_input.send_pointer(make_screen_info(output_info_list[static_cast<size_t>(screen_id)]), payload.horizontal, payload.vertical, action, payload.steps, horizontal_scroll);

            if(injected && (action == "down"))
            {
                pointer_down = true;
            }
            else if(action == "up")
            {
                if(injected)
                {
                    pointer_down = false;
                }
                else
                {
                    release_desktop_pointer();
                    injected = restore_desktop_pointer();
                }
            }

            return injected ? static_cast<int32_t>(S_OK) : static_cast<int32_t>(E_FAIL);
        }

        bool handle_request(const screen_helper_request_t &request_value)
        {
            screen_helper_response_t response;

            if(request_value.type == screen_helper_request_type_t::inject_keyboard)
            {
                screen_helper_keyboard_t payload;

                if(!read_exact(pipe.get(), &payload, sizeof(payload)) || (payload.value_size > desktop_keyboard_command_t::MAXIMUM_TEXT_SIZE))
                {
                    return false;
                }

                string value(payload.value_size, '\0');

                if(!value.empty() && !read_exact(pipe.get(), value.data(), value.size()))
                {
                    return false;
                }

                bool desktop_ready = ensure_desktop();
                bool can_inject = (payload.command.action == desktop_keyboard_action_t::release) || (request_value.screen_id < output_info_list.size());
                bool sent = (desktop_ready && restore_desktop_key_state()) && (can_inject && keyboard.send_keyboard(payload.command, value));
                response.result = sent ? static_cast<int32_t>(S_OK) : static_cast<int32_t>(E_FAIL);
                return write_exact(pipe.get(), &response, sizeof(response));
            }

            if(request_value.type == screen_helper_request_type_t::inject_pointer)
            {
                screen_helper_pointer_t payload;

                if(!read_exact(pipe.get(), &payload, sizeof(payload)))
                {
                    return false;
                }

                response.result = ensure_desktop() ? inject_pointer(request_value.screen_id, payload) : static_cast<int32_t>(E_FAIL);
                return write_exact(pipe.get(), &response, sizeof(response));
            }

            if((request_value.type == screen_helper_request_type_t::capture_screen) && !ensure_output_list())
            {
                response.result = static_cast<int32_t>(E_FAIL);
                return write_exact(pipe.get(), &response, sizeof(response));
            }

            if(request_value.screen_id >= output_list.size())
            {
                response.result = static_cast<int32_t>(E_INVALIDARG);
                return write_exact(pipe.get(), &response, sizeof(response));
            }

            auto &item = output_list[static_cast<size_t>(request_value.screen_id)];

            if(request_value.type == screen_helper_request_type_t::release_screen)
            {
                reset_output(item, 0);
                return write_exact(pipe.get(), &response, sizeof(response));
            }

            if(request_value.type != screen_helper_request_type_t::capture_screen)
            {
                return false;
            }

            bool use_cpu_copy = (request_value.reserved & screen_helper_request_t::COPY_TO_CPU) != 0u;

            if((item.use_cpu_copy != use_cpu_copy) || ((request_value.reserved & screen_helper_request_t::RESET_SHARED_TEXTURE) != 0u))
            {
                reset_output(item, 0);
                item.use_cpu_copy = use_cpu_copy;
            }

            update_frame(item);
            bool needs_handle = (item.available && !use_cpu_copy) && (request_value.generation != item.generation);
            uint64_t shared_handle = needs_handle ? duplicate_shared_handle(item) : 0u;
            screen_helper_frame_t frame{item.info.screen_id, item.info.width, item.info.height, item.info.left, item.info.top, item.revision, item.generation, shared_handle, item.error_code, item.available ? 1u : 0u};

            if(item.shared_texture)
            {
                D3D11_TEXTURE2D_DESC texture{};
                item.shared_texture->GetDesc(&texture);
                bool swap_axis = (item.rotation == DXGI_MODE_ROTATION_ROTATE90) || (item.rotation == DXGI_MODE_ROTATION_ROTATE270);
                frame.width = swap_axis ? texture.Height : texture.Width;
                frame.height = swap_axis ? texture.Width : texture.Height;
            }

            frame.rotation = item.rotation;
            frame.capture_time_nanosecond = chrono::duration_cast<chrono::nanoseconds>(item.capture_time.time_since_epoch()).count();

            if((use_cpu_copy && item.available) && ((request_value.revision != item.revision) || (request_value.generation != item.generation)))
            {
                frame.pixel_byte_count = static_cast<uint64_t>(item.pixel_buffer.size());
            }

            frame.cursor_visible = item.cursor.visible ? 1u : 0u;
            frame.cursor_embedded = item.cursor.embedded ? 1u : 0u;
            const auto &shape = item.cursor.shape;

            if(shape)
            {
                frame.shape_revision = shape->revision;
                frame.cursor_x = (item.info.left + static_cast<int64_t>(item.cursor.left)) + static_cast<int64_t>(shape->hotspot_x);
                frame.cursor_y = (item.info.top + static_cast<int64_t>(item.cursor.top)) + static_cast<int64_t>(shape->hotspot_y);
                frame.hotspot_x = shape->hotspot_x;
                frame.hotspot_y = shape->hotspot_y;
                frame.shape_width = shape->width;
                frame.shape_height = shape->height;
                frame.shape_type = shape->type;
                frame.shape_byte_count = (shape->revision != request_value.shape_revision) ? static_cast<uint32_t>(shape->rgba.size()) : 0u;
            }

            if(needs_handle && (frame.shared_handle == 0u))
            {
                response.result = static_cast<int32_t>(E_HANDLE);
            }

            bool delivered = write_exact(pipe.get(), &response, sizeof(response)) && ((response.result < 0) || (write_exact(pipe.get(), &frame, sizeof(frame)) && ((frame.shape_byte_count == 0u) || write_exact(pipe.get(), shape->rgba.data(), frame.shape_byte_count))));
            delivered = delivered && ((frame.pixel_byte_count == 0u) || write_exact(pipe.get(), item.pixel_buffer.data(), item.pixel_buffer.size()));

            if(frame.shared_handle != 0u)
            {
                uint64_t received = 0u;
                delivered = delivered && (read_exact(pipe.get(), &received, sizeof(received), INFINITE) && (received == frame.shared_handle));
                close_engine_handle(frame.shared_handle);
            }

            return delivered;
        }

        bool send_screen_list()
        {
            screen_helper_response_t response;
            auto now = chrono::steady_clock::now();

            if(now >= next_screen_list_refresh)
            {
                next_screen_list_refresh = now + SCREEN_LIST_REFRESH_INTERVAL;
                output_list_ready = false;
            }

            if(!ensure_output_list())
            {
                response.result = static_cast<int32_t>(E_FAIL);
                return write_exact(pipe.get(), &response, sizeof(response));
            }

            response.item_count = static_cast<uint32_t>(output_info_list.size());
            return write_exact(pipe.get(), &response, sizeof(response)) && (output_info_list.empty() || write_exact(pipe.get(), output_info_list.data(), output_info_list.size() * sizeof(screen_helper_screen_t)));
        }

    public:
        implementation(wstring pipe_name, uint32_t engine_process_id, uint64_t engine_creation_time, function<size_t(span<const desktop_keyboard_stroke_t>)> send_keyboard = {}) : pipe_name(move(pipe_name)), expected_process_id(engine_process_id), expected_creation_time(engine_creation_time), keyboard(move(send_keyboard))
        {
            engine_process.reset(OpenProcess(PROCESS_DUP_HANDLE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, expected_process_id));

            if(!engine_process || (get_creation_time(engine_process.get()) != expected_creation_time))
            {
                return;
            }

            auto descriptor = create_pipe_security(engine_process.get());

            if(!descriptor)
            {
                return;
            }

            SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), descriptor.get(), FALSE};
            HANDLE value = CreateNamedPipeW(this->pipe_name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1u, 65536u, 65536u, 0u, &security);

            if(value != INVALID_HANDLE_VALUE)
            {
                pipe.reset(value);
            }

            ensure_desktop();
        }

        int32_t run()
        {
            if(!pipe || !engine_process)
            {
                return 1;
            }

            relay = make_unique<keyboard_relay>(pipe_name, engine_process.get(), expected_process_id, expected_creation_time);

            while((WaitForSingleObject(engine_process.get(), 0u) == WAIT_TIMEOUT) && !stop_signal::get_instance().is_requested())
            {
                if(!connect_overlapped_pipe(pipe.get(), engine_process.get(), nullptr))
                {
                    break;
                }

                if(!authenticate_pipe())
                {
                    DisconnectNamedPipe(pipe.get());
                    continue;
                }

                while(!stop_signal::get_instance().is_requested())
                {
                    screen_helper_request_t request_value;

                    if(!read_exact(pipe.get(), &request_value, sizeof(request_value), INFINITE))
                    {
                        break;
                    }

                    if((request_value.magic != screen_helper_request_t::MAGIC) || (request_value.version != screen_helper_request_t::VERSION))
                    {
                        break;
                    }

                    if(!((request_value.type == screen_helper_request_type_t::get_screen_list) ? send_screen_list() : handle_request(request_value)))
                    {
                        break;
                    }
                }

                release_desktop_pointer();

                if(ensure_desktop())
                {
                    restore_desktop_pointer();
                }

                restore_desktop_key_state();
                keyboard.send_keyboard({});

                for(auto &item : output_list)
                {
                    reset_output(item, 0);
                }

                DisconnectNamedPipe(pipe.get());
            }

            relay.reset();
            return 0;
        }
};

screen_helper_server::screen_helper_server(wstring pipe_name, uint32_t engine_process_id, uint64_t engine_creation_time) : state(make_unique<implementation>(move(pipe_name), engine_process_id, engine_creation_time))
{
}

screen_helper_server::~screen_helper_server() = default;

int32_t screen_helper_server::run()
{
    return state->run();
}