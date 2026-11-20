#include "keyboard_broker.h"
#include "common/error.h"
#include "core/service_runtime.h"
#include "driver/keyboard/keyboard_decoder.h"
#include "driver/keyboard/keyboard_policy.h"
#include <Windows.h>
#include <stop_token>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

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
        static constexpr uint32_t KEYBOARD_KEY_PAUSE = static_cast<uint32_t>(VK_PAUSE);
        static constexpr uint32_t KEYBOARD_KEY_BREAK = static_cast<uint32_t>(VK_CANCEL);
        static constexpr uint32_t KEYBOARD_KEY_PRINT_SCREEN = static_cast<uint32_t>(VK_SNAPSHOT);
        static constexpr uint32_t SCAN_CODE_MASK = 0xffu;
        static constexpr uint32_t EXTENDED_SCAN_PREFIX = 0xe000u;
        static constexpr uint64_t FOCUS_LEASE_MILLISECOND = 500u;
        static constexpr uint32_t KEYBOARD_MESSAGE_WAIT_MILLISECOND = 5u;
        static constexpr size_t KEYBOARD_STATE_SIZE = 256u;
        static constexpr size_t MODIFIER_KEY_COUNT = 3u;
        static constexpr LRESULT SUPPRESSED_HOOK_RESULT = 1;
        static constexpr array<modifier_key_t, MODIFIER_KEY_COUNT> MODIFIER_KEY_LIST{modifier_key_t{KEYBOARD_KEY_SHIFT, KEYBOARD_KEY_LEFT_SHIFT, KEYBOARD_KEY_RIGHT_SHIFT}, modifier_key_t{KEYBOARD_KEY_CONTROL, KEYBOARD_KEY_LEFT_CONTROL, KEYBOARD_KEY_RIGHT_CONTROL}, modifier_key_t{KEYBOARD_KEY_ALT, KEYBOARD_KEY_LEFT_ALT, KEYBOARD_KEY_RIGHT_ALT}};
        mutex state_mutex;
        keyboard_policy policy;
        keyboard_decoder decoder;
        deque<keyboard_packet_t> packet_queue;
        array<uint8_t, KEYBOARD_STATE_SIZE> key_state{};
        uint64_t window_id = 0u;
        uint64_t epoch = 0u;
        HHOOK hook = nullptr;
        bool body_reset_pending = false;
        exception_ptr worker_error;
        jthread worker;
        inline static atomic<implementation *> current = nullptr;
        friend class keyboard_broker;

        static bool enqueue(void *context, const keyboard_packet_t &packet)
        {
            auto self = static_cast<implementation *>(context);
            self->packet_queue.push_back(packet);
            return true;
        }

        static uint32_t get_physical_key(const KBDLLHOOKSTRUCT &event)
        {
            uint32_t key = static_cast<uint32_t>(event.vkCode);

            if(((key != KEYBOARD_KEY_SHIFT) && (key != KEYBOARD_KEY_CONTROL)) && (key != KEYBOARD_KEY_ALT))
            {
                return key;
            }

            uint32_t scan = static_cast<uint32_t>(event.scanCode) & SCAN_CODE_MASK;

            if((static_cast<uint32_t>(event.flags) & static_cast<uint32_t>(LLKHF_EXTENDED)) != 0u)
            {
                scan |= EXTENDED_SCAN_PREFIX;
            }

            uint32_t mapped = static_cast<uint32_t>(MapVirtualKeyW(scan, MAPVK_VSC_TO_VK_EX));
            bool shift = (key == KEYBOARD_KEY_SHIFT) && ((mapped == KEYBOARD_KEY_LEFT_SHIFT) || (mapped == KEYBOARD_KEY_RIGHT_SHIFT));
            bool control = (key == KEYBOARD_KEY_CONTROL) && ((mapped == KEYBOARD_KEY_LEFT_CONTROL) || (mapped == KEYBOARD_KEY_RIGHT_CONTROL));
            bool alt = (key == KEYBOARD_KEY_ALT) && ((mapped == KEYBOARD_KEY_LEFT_ALT) || (mapped == KEYBOARD_KEY_RIGHT_ALT));
            return ((shift || control) || alt) ? mapped : key;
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

            bool was_down = (key_state[key] & KEY_DOWN_MASK) != 0;
            uint8_t toggle = static_cast<uint8_t>(key_state[key] & KEY_TOGGLE_MASK);
            auto modifier_state = (((key_state[KEYBOARD_KEY_SHIFT] | key_state[KEYBOARD_KEY_CONTROL]) | key_state[KEYBOARD_KEY_ALT]) | key_state[KEYBOARD_KEY_LEFT_META]) | key_state[KEYBOARD_KEY_RIGHT_META];
            bool caps_shortcut = ((key == KEYBOARD_KEY_CAPS_LOCK) && policy.is_active(GetTickCount64())) && ((modifier_state & KEY_DOWN_MASK) != 0);

            if(((down && !was_down) && ((key == KEYBOARD_KEY_CAPS_LOCK) || (key == KEYBOARD_KEY_NUM_LOCK))) && !caps_shortcut)
            {
                toggle ^= KEY_TOGGLE_MASK;
            }

            key_state[key] = static_cast<uint8_t>(toggle | (down ? KEY_DOWN_MASK : uint8_t{0u}));

            for(const auto &modifier : MODIFIER_KEY_LIST)
            {
                if((key == modifier.left) || (key == modifier.right))
                {
                    key_state[modifier.generic] = static_cast<uint8_t>((key_state[modifier.left] | key_state[modifier.right]) & KEY_DOWN_MASK);
                }
            }

            result.repeat = down && was_down;
            result.shift = (key_state[KEYBOARD_KEY_SHIFT] & KEY_DOWN_MASK) != 0;
            result.ctrl = (key_state[KEYBOARD_KEY_CONTROL] & KEY_DOWN_MASK) != 0;
            result.alt = (key_state[KEYBOARD_KEY_ALT] & KEY_DOWN_MASK) != 0;
            result.win = ((key_state[KEYBOARD_KEY_LEFT_META] & KEY_DOWN_MASK) != 0) || ((key_state[KEYBOARD_KEY_RIGHT_META] & KEY_DOWN_MASK) != 0);
            result.alt_gr = result.ctrl && ((key_state[KEYBOARD_KEY_RIGHT_ALT] & KEY_DOWN_MASK) != 0);
            result.caps_lock = (key_state[KEYBOARD_KEY_CAPS_LOCK] & KEY_TOGGLE_MASK) != 0;
            result.num_lock = (key_state[KEYBOARD_KEY_NUM_LOCK] & KEY_TOGGLE_MASK) != 0;
            return result;
        }

        static LRESULT CALLBACK handle_keyboard_hook(int32_t code, WPARAM message, LPARAM data)
        {
            auto self = current.load(memory_order_acquire);

            if((code == HC_ACTION) && (self != nullptr))
            {
                try
                {
                    const auto &event = *reinterpret_cast<const KBDLLHOOKSTRUCT *>(data);
                    lock_guard lock(self->state_mutex);
                    auto packet = self->make_packet(get_physical_key(event), event.scanCode, (message == WM_KEYDOWN) || (message == WM_SYSKEYDOWN));
                    bool suppressed = self->policy.filter(packet, GetTickCount64(), enqueue, self);

                    if(suppressed)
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
                bool down = (static_cast<uint32_t>(GetAsyncKeyState(static_cast<int32_t>(key))) & ASYNC_KEY_DOWN_MASK) != 0u;
                key_state[key] = down ? KEY_DOWN_MASK : uint8_t{0u};
                uint32_t code = static_cast<uint32_t>(key);
                bool physical_key = (((code == KEYBOARD_KEY_PAUSE) || (code == KEYBOARD_KEY_BREAK)) || (code == KEYBOARD_KEY_PRINT_SCREEN)) || (MapVirtualKeyW(code, MAPVK_VK_TO_VSC) != 0u);

                bool modifier_alias = any_of(MODIFIER_KEY_LIST.begin(), MODIFIER_KEY_LIST.end(), [code](const modifier_key_t &modifier)
                {
                    return code == modifier.generic;
                });

                policy.seed(code, down, physical_key && !modifier_alias);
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

        void update(service_runtime &runtime, const function<void()> &desktop_callback, const function<void()> &language_callback, const function<void()> &screenshot_callback)
        {
            uint64_t next_window_id = runtime.get_current_window_id();
            bool runtime_physical = runtime.is_physical_mode();
            deque<keyboard_packet_t> pending;
            keyboard_lease_t focus;
            bool physical_mode = false;
            optional<bool> requested_physical;
            bool reset_decoder = false;
            bool context_changed = false;
            bool open_desktop = false;
            bool take_screenshot = false;
            uint64_t now = GetTickCount64();
            {
                lock_guard lock(state_mutex);

                if(worker_error)
                {
                    rethrow_exception(worker_error);
                }

                requested_physical = policy.synchronize_mode(runtime_physical);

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
                take_screenshot = policy.consume_screenshot_request(now);
                policy.listening = true;
                physical_mode = policy.physical;
                pending.swap(packet_queue);
            }

            if((body_reset_pending && runtime.reset_body_center()) && runtime.reset_world_origin())
            {
                body_reset_pending = false;
                runtime.publish_tracking();
            }

            if(reset_decoder)
            {
                decoder.reset_state();
            }

            if(requested_physical)
            {
                runtime.set_physical_mode(*requested_physical);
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

            if(take_screenshot && screenshot_callback)
            {
                screenshot_callback();
            }

            if(open_desktop && desktop_callback)
            {
                desktop_callback();
            }
        }

    public:
        implementation()
        {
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
            worker.request_stop();
        }
};

keyboard_broker::keyboard_broker() : state(make_unique<implementation>())
{
}

keyboard_broker::~keyboard_broker() = default;

void keyboard_broker::update(service_runtime &runtime)
{
    state->update(runtime, on_desktop_requested, on_language_requested, on_screenshot_requested);
}