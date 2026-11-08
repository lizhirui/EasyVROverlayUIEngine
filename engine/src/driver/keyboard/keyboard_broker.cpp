#include "keyboard_broker.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "core/service_runtime.h"
#include "driver/keyboard/keyboard_decoder.h"
#include "driver/keyboard/keyboard_policy.h"
#include <Windows.h>
#include <stop_token>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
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

        static constexpr uint32_t ASYNC_KEY_DOWN_MASK = 0x8000u;
        static constexpr uint8_t KEY_DOWN_MASK = 0x80u;
        static constexpr uint8_t KEY_TOGGLE_MASK = 0x01u;
        static constexpr uint64_t FOCUS_LEASE_MILLISECOND = 500u;
        static constexpr uint32_t KEYBOARD_MESSAGE_WAIT_MILLISECOND = 5u;
        static constexpr int32_t KEYBOARD_HOTKEY_ID = 1;
        static constexpr size_t KEYBOARD_STATE_SIZE = 256u;
        static constexpr size_t MODIFIER_KEY_COUNT = 3u;
        static constexpr LRESULT SUPPRESSED_HOOK_RESULT = 1;
        static constexpr array<modifier_key_t, MODIFIER_KEY_COUNT> MODIFIER_KEY_LIST{modifier_key_t{VK_SHIFT, VK_LSHIFT, VK_RSHIFT}, modifier_key_t{VK_CONTROL, VK_LCONTROL, VK_RCONTROL}, modifier_key_t{VK_MENU, VK_LMENU, VK_RMENU}};
        mutex state_mutex;
        keyboard_policy policy;
        keyboard_decoder decoder;
        deque<keyboard_packet_t> packet_queue;
        array<uint8_t, KEYBOARD_STATE_SIZE> key_state{};
        uint64_t window_id = 0u;
        uint64_t epoch = 0u;
        HHOOK hook = nullptr;
        bool registered = false;
        bool body_reset_pending = false;
        jthread worker;
        inline static implementation *current = nullptr;
        friend class keyboard_broker;

        static bool enqueue(void *context, const keyboard_packet_t &packet)
        {
            auto self = static_cast<implementation *>(context);
            self->packet_queue.push_back(packet);
            return true;
        }

        keyboard_packet_t make_packet(uint32_t key, uint32_t scan, bool down)
        {
            keyboard_packet_t result;
            result.key = key;
            result.scan = scan;
            result.down = down;

            if(static_cast<size_t>(key) >= key_state.size())
            {
                return result;
            }

            bool was_down = (key_state[key] & KEY_DOWN_MASK) != 0;
            uint8_t toggle = static_cast<uint8_t>(key_state[key] & KEY_TOGGLE_MASK);

            if((down && !was_down) && ((key == VK_CAPITAL) || (key == VK_NUMLOCK)))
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
            result.shift = (key_state[VK_SHIFT] & KEY_DOWN_MASK) != 0;
            result.ctrl = (key_state[VK_CONTROL] & KEY_DOWN_MASK) != 0;
            result.alt = (key_state[VK_MENU] & KEY_DOWN_MASK) != 0;
            result.win = ((key_state[VK_LWIN] & KEY_DOWN_MASK) != 0) || ((key_state[VK_RWIN] & KEY_DOWN_MASK) != 0);
            result.alt_gr = result.ctrl && ((key_state[VK_RMENU] & KEY_DOWN_MASK) != 0);
            result.caps_lock = (key_state[VK_CAPITAL] & KEY_TOGGLE_MASK) != 0;
            result.num_lock = (key_state[VK_NUMLOCK] & KEY_TOGGLE_MASK) != 0;
            return result;
        }

        static LRESULT CALLBACK handle_keyboard_hook(int32_t code, WPARAM message, LPARAM data)
        {
            auto self = current;

            if((code >= HC_ACTION) && (self != nullptr))
            {
                try
                {
                    const auto &event = *reinterpret_cast<const KBDLLHOOKSTRUCT *>(data);
                    lock_guard lock(self->state_mutex);
                    auto packet = self->make_packet(event.vkCode, event.scanCode, (message == WM_KEYDOWN) || (message == WM_SYSKEYDOWN));
                    bool suppressed = self->policy.filter(packet, GetTickCount64(), enqueue, self);

                    if(suppressed)
                    {
                        return SUPPRESSED_HOOK_RESULT;
                    }
                }
                catch(...)
                {
                    lock_guard lock(self->state_mutex);
                    self->policy.focus = keyboard_lease_t{};
                    self->policy.physical = false;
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
                policy.seed(static_cast<uint32_t>(key), down);
            }

            key_state[VK_CAPITAL] |= GetKeyState(VK_CAPITAL) & KEY_TOGGLE_MASK;
            key_state[VK_NUMLOCK] |= GetKeyState(VK_NUMLOCK) & KEY_TOGGLE_MASK;
            registered = RegisterHotKey(nullptr, KEYBOARD_HOTKEY_ID, MOD_NOREPEAT, VK_PAUSE) != FALSE;
            current = this;
            hook = SetWindowsHookExW(WH_KEYBOARD_LL, handle_keyboard_hook, GetModuleHandleW(nullptr), 0u);

            if(hook == nullptr)
            {
                fail(error_key_t::keyboard_hook_unavailable);
            }
        }

        void release_hook() noexcept
        {
            current = nullptr;

            if(hook != nullptr)
            {
                UnhookWindowsHookEx(hook);
                hook = nullptr;
            }

            if(registered)
            {
                UnregisterHotKey(nullptr, KEYBOARD_HOTKEY_ID);
                registered = false;
            }
        }

        void run(stop_token stopping, promise<void> started)
        {
            bool ready = false;

            try
            {
                initialize();
                started.set_value();
                ready = true;

                while(!stopping.stop_requested())
                {
                    MsgWaitForMultipleObjectsEx(0u, nullptr, KEYBOARD_MESSAGE_WAIT_MILLISECOND, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                    MSG message{};

                    while(PeekMessageW(&message, nullptr, 0u, 0u, PM_REMOVE))
                    {
                        if(message.message == WM_QUIT)
                        {
                            break;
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
            }

            lock_guard lock(state_mutex);
            policy.focus = keyboard_lease_t{};
            policy.physical = false;
            release_hook();
        }

        void update(service_runtime &runtime)
        {
            uint64_t next_window_id = runtime.get_current_window_id();
            bool runtime_physical = runtime.is_physical_mode();
            deque<keyboard_packet_t> pending;
            keyboard_lease_t focus;
            bool physical_mode = false;
            optional<bool> requested_physical;
            bool reset_decoder = false;
            uint64_t now = GetTickCount64();
            {
                lock_guard lock(state_mutex);
                requested_physical = policy.synchronize_mode(runtime_physical);
                bool body_reset_requested = policy.consume_body_reset_request();
                body_reset_pending = body_reset_pending || body_reset_requested;

                if((next_window_id != window_id) || ((policy.focus.deadline != 0u) && (now >= policy.focus.deadline)))
                {
                    window_id = next_window_id;
                    policy.focus.epoch++;
                }

                reset_decoder = epoch != policy.focus.epoch;
                epoch = policy.focus.epoch;
                focus = keyboard_lease_t{window_id, epoch, now + FOCUS_LEASE_MILLISECOND};
                policy.focus = focus;
                policy.listening = true;
                physical_mode = policy.physical;
                pending.swap(packet_queue);
            }

            if(body_reset_pending && runtime.reset_body_center())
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
                if((!physical_mode || packet.is_expired(now)) || !packet.owner.is_same_input_context(focus))
                {
                    if(!packet.down)
                    {
                        runtime.release_key_state(keyboard_decoder::get_key_name(packet.key));
                    }

                    decoder.reset_state();
                    continue;
                }

                u32string translated = decoder.decode_text(packet);

                if(packet.down)
                {
                    runtime.handle_key_input(keyboard_decoder::get_key_name(packet.key), packet.shift, packet.ctrl && !packet.alt_gr, translated, packet.alt && !packet.alt_gr, packet.win);
                }
                else
                {
                    runtime.handle_key_up(keyboard_decoder::get_key_name(packet.key), packet.shift, packet.ctrl && !packet.alt_gr, packet.alt && !packet.alt_gr, packet.win);
                }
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
    state->update(runtime);
}