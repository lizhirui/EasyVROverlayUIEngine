#include "screen_helper_client.h"
#include "screen_helper_protocol.h"
#include "common/error.h"
#include <Windows.h>
#include <d3d11_1.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

using namespace std;
using Microsoft::WRL::ComPtr;

class screen_helper_client::implementation
{
    private:
        using handle_ptr = unique_ptr<void, decltype([](HANDLE value)
        {
            CloseHandle(value);
        })>;

        struct frame_t
        {
            screen_helper_frame_t value;
            handle_ptr shared;
            uint64_t connection = 0u;
            screen_cursor_t cursor;
            vector<uint8_t> pixel_buffer;
        };

        struct capture_t
        {
            optional<frame_t> frame;
            bool pending = false;
            uint64_t shape_revision = 0u;
            shared_ptr<const screen_pointer_image_t> shape;
        };

        struct request_t
        {
            screen_helper_request_t value;
            variant<monostate, screen_helper_pointer_t, screen_helper_keyboard_t> payload;
            string text;
            weak_ptr<capture_t> capture;
            uint64_t connection = 0u;
            shared_ptr<const screen_pointer_image_t> known_shape;
        };

        struct output_t
        {
            uint64_t generation = 0u;
            uint64_t revision = 0u;
            uint64_t connection = 0u;
            bool reset_shared_texture = false;
            bool use_cpu_copy = false;
            ComPtr<ID3D11Texture2D> shared_texture;
            ComPtr<IDXGIKeyedMutex> keyed_mutex;
            screen_surface_t surface;
            optional<frame_t> pending_frame;
            shared_ptr<capture_t> capture = make_shared<capture_t>();
        };

        struct release_state_t
        {
            bool pending = false;
            bool completed = false;
        };

        static constexpr DWORD CONNECT_TIMEOUT = 10000u;
        static constexpr DWORD CONNECT_INTERVAL = 25u;
        static constexpr uint64_t PRODUCER_KEY = 0u;
        static constexpr uint64_t CONSUMER_KEY = 1u;
        static constexpr uint32_t TEXTURE_MIP_LEVEL_COUNT = 1u;
        static constexpr uint32_t TEXTURE_ARRAY_SIZE = 1u;
        static constexpr uint32_t TEXTURE_SAMPLE_COUNT = 1u;
        static constexpr chrono::seconds SCREEN_LIST_REFRESH_INTERVAL{1};
        inline static atomic<uint64_t> NEXT_GENERATION{1u};
        wstring pipe_name;
        handle_ptr stop_event{CreateEventW(nullptr, TRUE, FALSE, nullptr)};
        handle_ptr io_event{CreateEventW(nullptr, TRUE, FALSE, nullptr)};
        handle_ptr pipe;
        uint64_t connection = 0u;
        atomic<bool> connected = false;
        mutex queue_mutex;
        condition_variable_any queue_condition;
        deque<request_t> request_queue;
        deque<request_t> input_queue;
        vector<screen_info_t> screen_list;
        bool screen_list_ready = false;
        bool screen_list_pending = false;
        release_state_t keyboard_release;
        release_state_t pointer_release;
        chrono::steady_clock::time_point next_screen_list_request{};
        bool failed = false;
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        unordered_map<uint64_t, output_t> output_map;
        jthread worker;

        template <typename pointer_type, typename transfer_type>
        bool transfer_exact(pointer_type buffer, size_t size, transfer_type transfer)
        {
            const HANDLE WAIT_LIST[]{stop_event.get(), io_event.get()};

            while(size != 0u)
            {
                OVERLAPPED operation{};
                operation.hEvent = io_event.get();
                ResetEvent(io_event.get());
                DWORD transferred = 0u;
                DWORD requested = static_cast<DWORD>(min(size, static_cast<size_t>(numeric_limits<DWORD>::max())));

                if(!transfer(pipe.get(), buffer, requested, &transferred, &operation))
                {
                    if(GetLastError() != ERROR_IO_PENDING)
                    {
                        return false;
                    }

                    if(WaitForMultipleObjects(static_cast<DWORD>(std::size(WAIT_LIST)), WAIT_LIST, FALSE, CONNECT_TIMEOUT) != (WAIT_OBJECT_0 + 1u))
                    {
                        CancelIoEx(pipe.get(), &operation);
                        GetOverlappedResult(pipe.get(), &operation, &transferred, TRUE);
                        return false;
                    }

                    if(!GetOverlappedResult(pipe.get(), &operation, &transferred, FALSE))
                    {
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

        bool read_exact(void *buffer, size_t size)
        {
            return transfer_exact(static_cast<uint8_t *>(buffer), size, ReadFile);
        }

        bool write_exact(const void *buffer, size_t size)
        {
            return transfer_exact(static_cast<const uint8_t *>(buffer), size, WriteFile);
        }

        bool connect()
        {
            if(pipe)
            {
                return true;
            }

            auto deadline = chrono::steady_clock::now() + chrono::milliseconds(CONNECT_TIMEOUT);

            do
            {
                HANDLE value = CreateFileW(pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0u, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);

                if(value != INVALID_HANDLE_VALUE)
                {
                    pipe.reset(value);
                    connection++;
                    return true;
                }

                DWORD error = GetLastError();

                if((error != ERROR_PIPE_BUSY) && (error != ERROR_FILE_NOT_FOUND))
                {
                    return false;
                }

                if(WaitForSingleObject(stop_event.get(), CONNECT_INTERVAL) != WAIT_TIMEOUT)
                {
                    return false;
                }
            }
            while(chrono::steady_clock::now() < deadline);
            return false;
        }

        void disconnect()
        {
            pipe.reset();
            connected.store(false);
        }

        static shared_ptr<void> share_texture(ComPtr<ID3D11Texture2D> texture)
        {
            return shared_ptr<void>(texture.Detach(), [](void *native)
            {
                static_cast<ID3D11Texture2D *>(native)->Release();
            });
        }

        bool open_frame(output_t &output, const frame_t &ready)
        {
            const auto &frame = ready.value;

            if((output.generation == frame.generation) && (output.connection == ready.connection))
            {
                return static_cast<bool>(output.shared_texture);
            }

            ComPtr<ID3D11Device1> device1;

            if(!ready.shared || FAILED(device.As(&device1)))
            {
                return false;
            }

            ComPtr<ID3D11Texture2D> source;

            if(FAILED(device1->OpenSharedResource1(ready.shared.get(), IID_PPV_ARGS(&source))))
            {
                output.use_cpu_copy = true;
                return false;
            }

            ComPtr<IDXGIKeyedMutex> mutex;

            if(FAILED(source.As(&mutex)))
            {
                return false;
            }

            D3D11_TEXTURE2D_DESC description{};
            source->GetDesc(&description);
            description.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
            description.ArraySize = TEXTURE_ARRAY_SIZE;
            description.SampleDesc.Count = TEXTURE_SAMPLE_COUNT;
            description.Usage = D3D11_USAGE_DEFAULT;
            description.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            description.CPUAccessFlags = 0u;
            description.MiscFlags = 0u;
            ComPtr<ID3D11Texture2D> target;

            if(FAILED(device->CreateTexture2D(&description, nullptr, (&target))))
            {
                return false;
            }

            output.shared_texture = move(source);
            output.keyed_mutex = move(mutex);
            output.surface.texture = share_texture(move(target));
            output.surface.width = frame.width;
            output.surface.height = frame.height;
            output.surface.generation = NEXT_GENERATION.fetch_add(1u);
            output.generation = frame.generation;
            output.connection = ready.connection;
            output.revision = 0u;
            output.surface.available = false;
            return true;
        }

        bool exchange_request(request_t &item, screen_helper_response_t &response)
        {
            if(!connect())
            {
                return false;
            }

            if(item.connection != connection)
            {
                item.value.generation = 0u;
                item.value.shape_revision = 0u;
            }

            bool sent = write_exact(&item.value, sizeof(item.value));

            if(auto payload = get_if<screen_helper_pointer_t>(&item.payload))
            {
                sent = sent && write_exact(payload, sizeof(*payload));
            }
            else if(auto keyboard = get_if<screen_helper_keyboard_t>(&item.payload))
            {
                sent = (sent && write_exact(keyboard, sizeof(*keyboard))) && (item.text.empty() || write_exact(item.text.data(), item.text.size()));
            }

            return (sent && read_exact(&response, sizeof(response))) && ((response.magic == screen_helper_request_t::MAGIC) && (response.version == screen_helper_request_t::VERSION));
        }

        optional<vector<screen_info_t>> read_screen_list(uint32_t count)
        {
            vector<screen_helper_screen_t> value_list(count);

            if(!value_list.empty() && !read_exact(value_list.data(), value_list.size() * sizeof(screen_helper_screen_t)))
            {
                disconnect();
                return {};
            }

            vector<screen_info_t> result;
            result.reserve(value_list.size());

            for(const auto &value : value_list)
            {
                u32string name;

                for(char32_t character : value.name)
                {
                    if(character == U'\0')
                    {
                        break;
                    }

                    name += character;
                }

                result.push_back(screen_info_t{value.screen_id, move(name), static_cast<size_t>(value.width), static_cast<size_t>(value.height), static_cast<int32_t>(value.left), static_cast<int32_t>(value.top)});
            }

            return result;
        }

        bool read_cursor(frame_t &frame, const request_t &request)
        {
            const auto &value = frame.value;
            frame.cursor.embedded = value.cursor_embedded != 0u;

            if(value.shape_revision == 0u)
            {
                return value.shape_byte_count == 0u;
            }

            if(value.shape_byte_count != 0u)
            {
                auto image = make_shared<screen_pointer_image_t>();
                image->type = value.shape_type;
                image->width = value.shape_width;
                image->height = value.shape_height;
                image->hotspot_x = value.hotspot_x;
                image->hotspot_y = value.hotspot_y;

                if(!screen_pointer::is_image_valid(*image, value.shape_byte_count))
                {
                    return false;
                }

                image->rgba.resize(value.shape_byte_count);

                if(!read_exact(image->rgba.data(), image->rgba.size()))
                {
                    return false;
                }

                image->revision = screen_pointer::get_next_shape_revision();
                frame.cursor.shape = move(image);
            }
            else if(request.value.shape_revision == value.shape_revision)
            {
                frame.cursor.shape = request.known_shape;
            }

            if(!frame.cursor.shape)
            {
                return false;
            }

            // DXGI output rectangles, including the virtual desktop, are signed 32-bit coordinates.
            constexpr int64_t MINIMUM_COORDINATE = numeric_limits<int32_t>::min();
            constexpr int64_t MAXIMUM_COORDINATE = numeric_limits<int32_t>::max();
            const auto &shape = *frame.cursor.shape;
            constexpr int64_t MINIMUM_HOTSPOT = MINIMUM_COORDINATE * int64_t{2};
            constexpr int64_t MAXIMUM_HOTSPOT = (MAXIMUM_COORDINATE * int64_t{2}) + static_cast<int64_t>(screen_pointer_image_t::MAXIMUM_EDGE);
            int64_t left = (clamp(value.cursor_x, MINIMUM_HOTSPOT, MAXIMUM_HOTSPOT) - clamp(value.left, MINIMUM_COORDINATE, MAXIMUM_COORDINATE)) - static_cast<int64_t>(shape.hotspot_x);
            int64_t top = (clamp(value.cursor_y, MINIMUM_HOTSPOT, MAXIMUM_HOTSPOT) - clamp(value.top, MINIMUM_COORDINATE, MAXIMUM_COORDINATE)) - static_cast<int64_t>(shape.hotspot_y);
            frame.cursor.left = static_cast<int32_t>(clamp(left, MINIMUM_COORDINATE, MAXIMUM_COORDINATE));
            frame.cursor.top = static_cast<int32_t>(clamp(top, MINIMUM_COORDINATE, MAXIMUM_COORDINATE));
            frame.cursor.visible = value.cursor_visible != 0u;
            return true;
        }

        static pair<uint64_t, uint64_t> get_frame_pixel_extent(const screen_helper_frame_t &frame)
        {
            bool swap_axis = (frame.rotation == DXGI_MODE_ROTATION_ROTATE90) || (frame.rotation == DXGI_MODE_ROTATION_ROTATE270);
            return swap_axis ? make_pair(frame.height, frame.width) : make_pair(frame.width, frame.height);
        }

        bool read_pixel_buffer(frame_t &frame, const request_t &request)
        {
            if(frame.value.pixel_byte_count == 0u)
            {
                return true;
            }

            auto [width, height] = get_frame_pixel_extent(frame.value);
            constexpr uint64_t DIMENSION_LIMIT = screen_helper_request_t::MAXIMUM_CPU_TEXTURE_DIMENSION;

            if((((request.value.reserved & screen_helper_request_t::COPY_TO_CPU) == 0u) || ((width == 0u) || (width > DIMENSION_LIMIT))) || ((height == 0u) || (height > DIMENSION_LIMIT)))
            {
                return false;
            }

            uint64_t byte_count = (width * height) * static_cast<uint64_t>(screen_helper_request_t::PIXEL_BYTE_COUNT);

            if(frame.value.pixel_byte_count != byte_count)
            {
                return false;
            }

            frame.pixel_buffer.resize(static_cast<size_t>(byte_count));
            return read_exact(frame.pixel_buffer.data(), frame.pixel_buffer.size());
        }

        frame_t read_frame(const screen_helper_response_t &response, const request_t &request)
        {
            frame_t frame;
            frame.connection = connection;

            if(response.result < 0)
            {
                frame.value.error_code = response.result;
            }
            else if(!read_exact(&frame.value, sizeof(frame.value)))
            {
                disconnect();
                frame.value = {};
                frame.value.error_code = static_cast<int32_t>(E_FAIL);
            }

            if(((response.result >= 0) && pipe) && (!read_cursor(frame, request) || !read_pixel_buffer(frame, request)))
            {
                disconnect();
                frame = {};
                frame.value.error_code = static_cast<int32_t>(E_INVALIDARG);
            }

            if(pipe && (frame.value.shared_handle != 0u))
            {
                HANDLE borrowed = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(frame.value.shared_handle));
                HANDLE local = nullptr;

                if(DuplicateHandle(GetCurrentProcess(), borrowed, GetCurrentProcess(), &local, 0u, FALSE, DUPLICATE_SAME_ACCESS))
                {
                    frame.shared.reset(local);
                }

                if(!write_exact(&frame.value.shared_handle, sizeof(frame.value.shared_handle)))
                {
                    disconnect();
                    frame = {};
                    frame.value.error_code = static_cast<int32_t>(E_FAIL);
                }
            }

            return frame;
        }

        void process_request(request_t item)
        {
            auto type = item.value.type;

            if((type == screen_helper_request_type_t::capture_screen) && item.capture.expired())
            {
                return;
            }

            screen_helper_response_t response;

            if(!exchange_request(item, response))
            {
                disconnect();
                response.result = static_cast<int32_t>(E_FAIL);
            }

            if(type == screen_helper_request_type_t::get_screen_list)
            {
                auto result = (response.result >= 0) ? read_screen_list(response.item_count) : nullopt;
                lock_guard lock(queue_mutex);
                screen_list_pending = false;

                if(result)
                {
                    screen_list = move(*result);
                    screen_list_ready = true;
                }
            }
            else if(type == screen_helper_request_type_t::capture_screen)
            {
                auto frame = read_frame(response, item);
                lock_guard lock(queue_mutex);

                if(auto capture = item.capture.lock())
                {
                    capture->pending = false;
                    capture->shape_revision = frame.value.shape_revision;
                    capture->shape = frame.cursor.shape;
                    capture->frame = move(frame);
                }
            }
            else
            {
                auto keyboard = get_if<screen_helper_keyboard_t>(&item.payload);
                auto pointer = get_if<screen_helper_pointer_t>(&item.payload);
                bool releases_keyboard = keyboard && (keyboard->command.action == desktop_keyboard_action_t::release);
                bool releases_pointer = pointer && ((pointer->action == screen_helper_pointer_action_t::release) || (pointer->action == screen_helper_pointer_action_t::up));

                if(releases_keyboard || releases_pointer)
                {
                    lock_guard lock(queue_mutex);
                    auto &release = releases_keyboard ? keyboard_release : pointer_release;
                    release.pending = false;
                    release.completed = response.result >= 0;
                }
            }

            connected.store(static_cast<bool>(pipe));
        }

        void run(stop_token stopping) noexcept
        {
            try
            {
                while(!stopping.stop_requested())
                {
                    request_t item;
                    {
                        unique_lock lock(queue_mutex);

                        queue_condition.wait(lock, stopping, [this]()
                        {
                            return !input_queue.empty() || !request_queue.empty();
                        });

                        if(stopping.stop_requested())
                        {
                            break;
                        }

                        auto &queue = input_queue.empty() ? request_queue : input_queue;
                        item = move(queue.front());
                        queue.pop_front();
                    }

                    process_request(move(item));
                }
            }
            catch(...)
            {
                lock_guard lock(queue_mutex);
                failed = true;
                request_queue.clear();
                input_queue.clear();
            }

            disconnect();
        }

        void enqueue(request_t item)
        {
            auto type = item.value.type;
            auto &queue = ((type == screen_helper_request_type_t::inject_pointer) || (type == screen_helper_request_type_t::inject_keyboard)) ? input_queue : request_queue;
            queue.push_back(move(item));
            queue_condition.notify_one();
        }

        void request_screen_list()
        {
            auto now = chrono::steady_clock::now();

            if((!screen_list_pending && !failed) && (now >= next_screen_list_request))
            {
                enqueue({});
                screen_list_pending = true;
                next_screen_list_request = now + SCREEN_LIST_REFRESH_INTERVAL;
            }
        }

        void invalidate_shared_texture(output_t &output, HRESULT result)
        {
            output.surface.available = false;
            output.surface.error_code = static_cast<int32_t>(result);
            output.generation = 0u;
            output.revision = 0u;
            output.shared_texture.Reset();
            output.keyed_mutex.Reset();
            output.reset_shared_texture = true;
        }

        bool upload_cpu_frame(output_t &output, const frame_t &ready)
        {
            const auto &frame = ready.value;
            bool same_generation = (output.generation == frame.generation) && (output.connection == ready.connection);

            if(ready.pixel_buffer.empty())
            {
                return same_generation && (output.revision == frame.revision);
            }

            auto [width, height] = get_frame_pixel_extent(frame);
            uint32_t row_pitch = static_cast<uint32_t>(width) * screen_helper_request_t::PIXEL_BYTE_COUNT;

            if(!same_generation)
            {
                D3D11_TEXTURE2D_DESC description{};
                description.Width = static_cast<uint32_t>(width);
                description.Height = static_cast<uint32_t>(height);
                description.MipLevels = TEXTURE_MIP_LEVEL_COUNT;
                description.ArraySize = TEXTURE_ARRAY_SIZE;
                description.SampleDesc.Count = TEXTURE_SAMPLE_COUNT;
                description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                description.Usage = D3D11_USAGE_DEFAULT;
                description.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
                ComPtr<ID3D11Texture2D> target;

                if(FAILED(device->CreateTexture2D(&description, nullptr, (&target))))
                {
                    return false;
                }

                output.shared_texture.Reset();
                output.keyed_mutex.Reset();
                output.surface.texture = share_texture(move(target));
                output.surface.generation = NEXT_GENERATION.fetch_add(1u);
                output.surface.width = static_cast<size_t>(frame.width);
                output.surface.height = static_cast<size_t>(frame.height);
                output.generation = frame.generation;
                output.connection = ready.connection;
            }

            context->UpdateSubresource(static_cast<ID3D11Texture2D *>(output.surface.texture.get()), 0u, nullptr, ready.pixel_buffer.data(), row_pitch, 0u);
            output.revision = frame.revision;
            output.surface.revision++;
            output.surface.capture_time = chrono::steady_clock::time_point(chrono::duration_cast<chrono::steady_clock::duration>(chrono::nanoseconds(frame.capture_time_nanosecond)));
            return true;
        }

        bool apply_frame(output_t &output, const frame_t &ready)
        {
            const auto &frame = ready.value;
            output.surface.error_code = frame.error_code;
            output.surface.cursor = ready.cursor;
            output.surface.rotation = frame.rotation;

            if(output.use_cpu_copy)
            {
                output.surface.available = (frame.available != 0u) && upload_cpu_frame(output, ready);
                return true;
            }

            if((frame.available == 0u) || !open_frame(output, ready))
            {
                output.surface.available = false;
                return true;
            }

            if(frame.revision != output.revision)
            {
                // The renderer consumes the shared texture on its own D3D context when the producer is ready.
                HRESULT result = output.keyed_mutex->AcquireSync(CONSUMER_KEY, 0u);

                if(result == WAIT_TIMEOUT)
                {
                    return false;
                }

                if(result != S_OK)
                {
                    invalidate_shared_texture(output, result);
                    return true;
                }

                context->CopyResource(static_cast<ID3D11Texture2D *>(output.surface.texture.get()), output.shared_texture.Get());
                context->Flush();
                result = output.keyed_mutex->ReleaseSync(PRODUCER_KEY);

                if(FAILED(result))
                {
                    invalidate_shared_texture(output, result);
                    return true;
                }

                output.revision = frame.revision;
                output.surface.revision++;
                output.surface.capture_time = chrono::steady_clock::time_point(chrono::duration_cast<chrono::steady_clock::duration>(chrono::nanoseconds(frame.capture_time_nanosecond)));
            }

            output.surface.available = true;
            return true;
        }

    public:
        implementation(wstring pipe_name, const shared_ptr<void> &source_device) : pipe_name(move(pipe_name))
        {
            REQUIRE(stop_event && io_event);
            set_device(source_device);

            worker = jthread([this](stop_token stopping)
            {
                run(stopping);
            });
        }

        ~implementation()
        {
            worker.request_stop();
            SetEvent(stop_event.get());
            worker.join();
        }

        void set_device(const shared_ptr<void> &source_device)
        {
            refresh_screen_list();
            device = static_cast<ID3D11Device *>(source_device.get());
            device->GetImmediateContext(context.ReleaseAndGetAddressOf());
        }

        vector<screen_info_t> get_screen_list()
        {
            lock_guard lock(queue_mutex);

            if(!screen_list_ready)
            {
                request_screen_list();
            }

            return screen_list;
        }

        bool get_connected() const
        {
            return connected.load();
        }

        void refresh_screen_list()
        {
            lock_guard lock(queue_mutex);

            if(!failed)
            {
                for(const auto &entry : output_map)
                {
                    request_t item;
                    item.value.type = screen_helper_request_type_t::release_screen;
                    item.value.screen_id = entry.first;
                    enqueue(move(item));
                }

                screen_list_ready = false;
                next_screen_list_request = {};
                request_screen_list();
            }

            output_map.clear();
        }

        void release_screen(uint64_t screen_id)
        {
            lock_guard lock(queue_mutex);

            if((output_map.erase(screen_id) != 0u) && !failed)
            {
                request_t item;
                item.value.type = screen_helper_request_type_t::release_screen;
                item.value.screen_id = screen_id;
                enqueue(move(item));
            }
        }

        screen_surface_t capture_screen(uint64_t screen_id)
        {
            output_t *output = nullptr;
            {
                lock_guard lock(queue_mutex);

                if(!screen_list_ready || (screen_id >= screen_list.size()))
                {
                    request_screen_list();
                }

                if(failed || (screen_id >= screen_list.size()))
                {
                    return {};
                }

                output = &output_map[screen_id];

                if(auto &frame = output->capture->frame)
                {
                    output->pending_frame = move(frame);
                    frame.reset();
                }
            }

            if(output->pending_frame && apply_frame(*output, *output->pending_frame))
            {
                output->pending_frame.reset();
            }

            if(!output->pending_frame)
            {
                lock_guard lock(queue_mutex);

                if((!failed && !output->capture->pending) && !output->capture->frame)
                {
                    request_t item;
                    item.value.type = screen_helper_request_type_t::capture_screen;
                    item.value.screen_id = screen_id;
                    item.value.generation = output->generation;
                    item.value.revision = output->revision;
                    item.value.reserved = output->reset_shared_texture ? screen_helper_request_t::RESET_SHARED_TEXTURE : 0u;

                    if(output->use_cpu_copy)
                    {
                        item.value.reserved |= screen_helper_request_t::COPY_TO_CPU;
                    }

                    item.value.shape_revision = output->capture->shape_revision;
                    item.known_shape = output->capture->shape;
                    item.capture = output->capture;
                    item.connection = output->connection;
                    output->reset_shared_texture = false;
                    enqueue(move(item));
                    output->capture->pending = true;
                }
            }

            return output->surface;
        }

        bool inject_pointer(uint64_t screen_id, double horizontal, double vertical, string_view action, int64_t steps, bool horizontal_scroll)
        {
            screen_helper_pointer_t payload;
            payload.horizontal = horizontal;
            payload.vertical = vertical;
            payload.steps = steps;

            if(action == "move")
            {
                payload.action = screen_helper_pointer_action_t::move;
            }
            else if(action == "down")
            {
                payload.action = screen_helper_pointer_action_t::down;
            }
            else if(action == "up")
            {
                payload.action = screen_helper_pointer_action_t::up;
            }
            else if(action == "release")
            {
                payload.action = screen_helper_pointer_action_t::release;
            }
            else if(action == "scroll")
            {
                payload.action = horizontal_scroll ? screen_helper_pointer_action_t::scroll_horizontal : screen_helper_pointer_action_t::scroll_vertical;
            }
            else
            {
                return false;
            }

            lock_guard lock(queue_mutex);

            if(failed || ((payload.action != screen_helper_pointer_action_t::release) && (screen_id >= screen_list.size())))
            {
                return false;
            }

            if((payload.action == screen_helper_pointer_action_t::move) && !input_queue.empty())
            {
                auto &last = input_queue.back();
                auto previous = get_if<screen_helper_pointer_t>(&last.payload);

                if((previous && (previous->action == payload.action)) && (last.value.screen_id == screen_id))
                {
                    *previous = payload;
                    return true;
                }
            }

            request_t item;
            item.value.type = screen_helper_request_type_t::inject_pointer;
            item.value.screen_id = screen_id;
            item.payload = payload;
            enqueue(move(item));

            if(payload.action == screen_helper_pointer_action_t::up)
            {
                pointer_release = {true, false};
            }

            return true;
        }

        bool inject_keyboard(uint64_t screen_id, const desktop_keyboard_command_t &command, string_view value)
        {
            if(value.size() > desktop_keyboard_command_t::MAXIMUM_TEXT_SIZE)
            {
                return false;
            }

            lock_guard lock(queue_mutex);

            if(failed || ((command.action != desktop_keyboard_action_t::release) && (screen_id >= screen_list.size())))
            {
                return false;
            }

            request_t item;
            item.value.type = screen_helper_request_type_t::inject_keyboard;
            item.value.screen_id = screen_id;
            item.payload = screen_helper_keyboard_t{command, static_cast<uint32_t>(value.size())};
            item.text = value;
            enqueue(move(item));
            return true;
        }

        optional<bool> confirm_release(uint64_t screen_id, bool keyboard)
        {
            lock_guard lock(queue_mutex);
            auto &release = keyboard ? keyboard_release : pointer_release;

            if(exchange(release.completed, false))
            {
                return true;
            }

            if(failed)
            {
                return false;
            }

            if(!release.pending)
            {
                request_t item;
                item.value.screen_id = screen_id;

                if(keyboard)
                {
                    item.value.type = screen_helper_request_type_t::inject_keyboard;
                    item.payload = screen_helper_keyboard_t{};
                }
                else
                {
                    item.value.type = screen_helper_request_type_t::inject_pointer;
                    item.payload = screen_helper_pointer_t{screen_helper_pointer_action_t::release};
                }

                enqueue(move(item));
                release.pending = true;
            }

            return nullopt;
        }
};

static mutex configuration_gate;
static wstring configured_pipe;

void screen_helper_client::configure(wstring pipe_name)
{
    lock_guard lock(configuration_gate);
    configured_pipe = move(pipe_name);
}

bool screen_helper_client::get_configured()
{
    lock_guard lock(configuration_gate);
    return !configured_pipe.empty();
}

wstring screen_helper_client::get_pipe_name()
{
    lock_guard lock(configuration_gate);
    return configured_pipe;
}

screen_helper_client::screen_helper_client(const shared_ptr<void> &device)
{
    lock_guard lock(configuration_gate);
    state = make_unique<implementation>(configured_pipe, device);
}

screen_helper_client::~screen_helper_client() = default;

vector<screen_info_t> screen_helper_client::get_screen_list()
{
    return state->get_screen_list();
}

bool screen_helper_client::get_connected() const
{
    return state->get_connected();
}

void screen_helper_client::refresh_screen_list()
{
    state->refresh_screen_list();
}

void screen_helper_client::set_device(const shared_ptr<void> &device)
{
    state->set_device(device);
}

void screen_helper_client::release_screen(uint64_t screen_id)
{
    state->release_screen(screen_id);
}

screen_surface_t screen_helper_client::capture_screen(uint64_t screen_id)
{
    return state->capture_screen(screen_id);
}

bool screen_helper_client::inject_pointer(uint64_t screen_id, double horizontal, double vertical, string_view action, int64_t steps, bool horizontal_scroll)
{
    return state->inject_pointer(screen_id, horizontal, vertical, action, steps, horizontal_scroll);
}

bool screen_helper_client::inject_keyboard(uint64_t screen_id, const desktop_keyboard_command_t &command, string_view value)
{
    return state->inject_keyboard(screen_id, command, value);
}

optional<bool> screen_helper_client::confirm_keyboard_release(uint64_t screen_id)
{
    return state->confirm_release(screen_id, true);
}

optional<bool> screen_helper_client::confirm_pointer_release(uint64_t screen_id)
{
    return state->confirm_release(screen_id, false);
}