#include "rime_engine.h"
#include "application_support.h"
#include <easyvrui.h>
#include <rime_api.h>
#include <rime/key_table.h>
#include <rime/candidate.h>
#include <rime/context.h>
#include <rime/service.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

using namespace std;

extern void rime_require_module_octagram();

class rime_engine::implementation
{
    private:
        static constexpr char DISTRIBUTION_NAME[] = "EasyVRUI IME";
        static constexpr char DISTRIBUTION_CODE_NAME[] = "easyvrui";
        static constexpr char DISTRIBUTION_VERSION[] = "1";
        static constexpr char APP_NAME[] = "rime.easyvrui";
        static constexpr char ASCII_MODE_OPTION[] = "ascii_mode";
        static constexpr char RIME_CONFIG_KEY_SCHEMA_ID[] = "schema/schema_id";
        static constexpr char RIME_CONFIG_KEY_PROCESSOR_LIST[] = "engine/processors";
        static constexpr char RIME_CONFIG_KEY_SEGMENTOR_LIST[] = "engine/segmentors";
        static constexpr char RIME_CONFIG_KEY_TRANSLATOR_LIST[] = "engine/translators";
        static constexpr char LOG_DIRECTORY[] = "";
        static constexpr int32_t ERROR_LOG_LEVEL = 2;
        static constexpr uint32_t FIRST_PRINTABLE_CHARACTER = 0x20u;
        static constexpr uint32_t DELETE_CHARACTER = 0x7fu;
        static constexpr uint32_t FIRST_LATIN1_CHARACTER = 0xa0u;
        static constexpr uint32_t LAST_LATIN1_CHARACTER = 0xffu;
        static constexpr uint32_t FIRST_SURROGATE = 0xd800u;
        static constexpr uint32_t LAST_SURROGATE = 0xdfffu;
        static constexpr uint32_t LAST_UNICODE_SCALAR = 0x10ffffu;
        static constexpr uint32_t UNICODE_KEYSYM_PREFIX = 0x01000000u;
        static constexpr char INITIALIZE_OPERATION[] = "rime_initialize";
        static constexpr char SINGLE_INSTANCE_OPERATION[] = "rime_acquire_single_instance";
        static constexpr char RESOURCE_DIRECTORY_OPERATION[] = "rime_open_resource_directory";
        static constexpr char USER_DIRECTORY_OPERATION[] = "rime_open_user_directory";
        static constexpr char SCHEMA_FILE_OPERATION[] = "rime_open_schema_file";
        static constexpr char DEPLOY_OPERATION[] = "rime_deploy";
        static constexpr char DEPLOY_SCHEMA_OPERATION[] = "rime_deploy_schema";
        static constexpr char CREATE_SESSION_OPERATION[] = "rime_create_session";
        static constexpr char DESTROY_SESSION_OPERATION[] = "rime_destroy_session";
        static constexpr char SELECT_SCHEMA_OPERATION[] = "rime_select_schema";
        static constexpr char GET_STATUS_OPERATION[] = "rime_get_status";
        static constexpr char GET_CONTEXT_OPERATION[] = "rime_get_context";
        static constexpr char CURSOR_OPERATION[] = "rime_convert_preedit_cursor";
        static constexpr char CANDIDATE_OPERATION[] = "rime_read_candidate_list";
        static constexpr char CANDIDATE_SPAN_OPERATION[] = "rime_read_candidate_input_span";
        static constexpr char SET_INPUT_OPERATION[] = "rime_set_input";
        static constexpr char COMMIT_COMPOSITION_OPERATION[] = "rime_commit_composition";
        static constexpr uint8_t UTF8_CONTINUATION_MASK = 0xc0u;
        static constexpr uint8_t UTF8_CONTINUATION_PREFIX = 0x80u;
        static constexpr char SET_ASCII_MODE_OPERATION[] = "rime_set_ascii_mode";
        inline static atomic<bool> instance_active = false;
        const unordered_map<u32string_view, string_view> KEY_ALIAS_MAP{{U"Space", "space"}, {U"Backspace", "BackSpace"}, {U"Enter", "Return"}, {U"Ctrl", "Control_L"}, {U"Control", "Control_L"}, {U"Shift", "Shift_L"}, {U"Alt", "Alt_L"}, {U"Meta", "Super_L"}, {U"Win", "Super_L"}, {U"CapsLock", "Caps_Lock"}, {U"NumLock", "Num_Lock"}, {U"ScrollLock", "Scroll_Lock"}, {U"PrintScreen", "Print"}, {U"PageUp", "Page_Up"}, {U"PageDown", "Page_Down"}, {U"LeftShift", "Shift_L"}, {U"RightShift", "Shift_R"}, {U"LeftCtrl", "Control_L"}, {U"RightCtrl", "Control_R"}, {U"LeftAlt", "Alt_L"}, {U"RightAlt", "Alt_R"}, {U"LeftMeta", "Super_L"}, {U"RightMeta", "Super_R"}};
        RimeApi *api = nullptr;
        RimeSessionId session = 0u;
        bool runtime_claimed = false;
        bool setup_started = false;
        string schema_id;
        string resource_path;
        string user_path;
        u32string commit_buffer;
        mutable mutex api_mutex;
        unordered_map<u32string, int32_t> pressed_keycode_map;

        template <typename record_type>
        static record_type create_record()
        {
            record_type result{};
            result.data_size = static_cast<int32_t>(sizeof(record_type) - sizeof(result.data_size));
            return result;
        }

        static string get_utf8_path(const filesystem::path &path)
        {
            auto text = filesystem::absolute(path).u8string();
            return string(reinterpret_cast<const char *>(text.data()), text.size());
        }

        static u32string get_text(const char *text)
        {
            return (text == nullptr) ? u32string{} : pinyin_ime_support::convert_str_to_u32str(text);
        }

        static optional<int32_t> get_character_keycode(char32_t character)
        {
            uint32_t scalar = static_cast<uint32_t>(character);

            if((((scalar < FIRST_PRINTABLE_CHARACTER) || ((scalar >= DELETE_CHARACTER) && (scalar < FIRST_LATIN1_CHARACTER))) || ((scalar >= FIRST_SURROGATE) && (scalar <= LAST_SURROGATE))) || (scalar > LAST_UNICODE_SCALAR))
            {
                return nullopt;
            }

            return static_cast<int32_t>((scalar <= LAST_LATIN1_CHARACTER) ? scalar : (UNICODE_KEYSYM_PREFIX | scalar));
        }

        optional<int32_t> get_keycode(const easyvrui::input_event_t &event) const
        {
            if((event.text.size() == 1u) && ((!event.ctrl && !event.alt) && !event.meta))
            {
                auto character = get_character_keycode(event.text.front());

                if(character.has_value())
                {
                    return character;
                }
            }

            if(event.key.size() == 1u)
            {
                return get_character_keycode(event.key.front());
            }

            auto alias = KEY_ALIAS_MAP.find(event.key);
            string name = (alias == KEY_ALIAS_MAP.end()) ? pinyin_ime_support::convert_u32str_to_str(event.key) : string(alias->second);

            if(name.empty())
            {
                return nullopt;
            }

            int32_t keycode = RimeGetKeycodeByName(name.c_str());
            return (keycode == static_cast<int32_t>(XK_VoidSymbol)) ? nullopt : optional<int32_t>{keycode};
        }

        static int32_t get_modifier_mask(const easyvrui::input_event_t &event, bool released)
        {
            int32_t result = 0;

            if(event.shift)
            {
                result |= static_cast<int32_t>(kShiftMask);
            }

            if(event.ctrl)
            {
                result |= static_cast<int32_t>(kControlMask);
            }

            if(event.alt)
            {
                result |= static_cast<int32_t>(kAltMask);
            }

            if(event.meta)
            {
                result |= static_cast<int32_t>(kSuperMask);
            }

            if(released)
            {
                result |= static_cast<int32_t>(kReleaseMask);
            }

            return result;
        }

        void verify_schema()
        {
            RimeConfig config{};

            auto close_config = [this](RimeConfig *value)
            {
                api->config_close(value);
            };

            unique_ptr<RimeConfig, decltype(close_config)> config_guard(&config, close_config);
            PINYIN_IME_REQUIRE(api->schema_open(schema_id.c_str(), &config) != False, easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            const char *configured_schema_id = api->config_get_cstring(&config, RIME_CONFIG_KEY_SCHEMA_ID);
            PINYIN_IME_REQUIRE((configured_schema_id != nullptr) && (string_view(configured_schema_id) == schema_id), easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            PINYIN_IME_REQUIRE(api->config_list_size(&config, RIME_CONFIG_KEY_PROCESSOR_LIST) > 0u, easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            PINYIN_IME_REQUIRE(api->config_list_size(&config, RIME_CONFIG_KEY_SEGMENTOR_LIST) > 0u, easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            PINYIN_IME_REQUIRE(api->config_list_size(&config, RIME_CONFIG_KEY_TRANSLATOR_LIST) > 0u, easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            auto status = create_record<RimeStatus>();

            auto release_status = [this](RimeStatus *value)
            {
                api->free_status(value);
            };

            unique_ptr<RimeStatus, decltype(release_status)> status_guard(&status, release_status);
            PINYIN_IME_REQUIRE(api->get_status(session, &status) != False, easyvrui::error_key_t::operation_failed, GET_STATUS_OPERATION);
            PINYIN_IME_REQUIRE((status.schema_id != nullptr) && (string_view(status.schema_id) == schema_id), easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            PINYIN_IME_REQUIRE(status.is_disabled == False, easyvrui::error_key_t::operation_failed, INITIALIZE_OPERATION);
        }

        void initialize_runtime(const filesystem::path &resource_directory, const filesystem::path &user_directory)
        {
            PINYIN_IME_REQUIRE(!schema_id.empty() && (schema_id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == string::npos), easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            PINYIN_IME_REQUIRE(!resource_directory.empty() && filesystem::is_directory(resource_directory), easyvrui::error_key_t::operation_failed, RESOURCE_DIRECTORY_OPERATION);
            PINYIN_IME_REQUIRE(filesystem::is_regular_file(resource_directory / (schema_id + ".schema.yaml")), easyvrui::error_key_t::operation_failed, SCHEMA_FILE_OPERATION);
            PINYIN_IME_REQUIRE(!user_directory.empty(), easyvrui::error_key_t::operation_failed, USER_DIRECTORY_OPERATION);
            filesystem::create_directories(user_directory);
            PINYIN_IME_REQUIRE(filesystem::is_directory(user_directory), easyvrui::error_key_t::operation_failed, USER_DIRECTORY_OPERATION);
            resource_path = get_utf8_path(resource_directory);
            user_path = get_utf8_path(user_directory);
            bool expected = false;
            PINYIN_IME_REQUIRE(instance_active.compare_exchange_strong(expected, true), easyvrui::error_key_t::operation_failed, SINGLE_INSTANCE_OPERATION);
            runtime_claimed = true;
            rime_require_module_octagram();
            api = rime_get_api();
            PINYIN_IME_REQUIRE(api != nullptr, easyvrui::error_key_t::operation_failed, INITIALIZE_OPERATION);
            PINYIN_IME_REQUIRE(RIME_API_AVAILABLE(api, change_page), easyvrui::error_key_t::operation_failed, INITIALIZE_OPERATION);
            PINYIN_IME_REQUIRE(RIME_API_AVAILABLE(api, set_input), easyvrui::error_key_t::operation_failed, SET_INPUT_OPERATION);
            PINYIN_IME_REQUIRE(RIME_API_AVAILABLE(api, commit_composition), easyvrui::error_key_t::operation_failed, COMMIT_COMPOSITION_OPERATION);
            auto traits = create_record<RimeTraits>();
            traits.shared_data_dir = resource_path.c_str();
            traits.user_data_dir = user_path.c_str();
            traits.distribution_name = DISTRIBUTION_NAME;
            traits.distribution_code_name = DISTRIBUTION_CODE_NAME;
            traits.distribution_version = DISTRIBUTION_VERSION;
            traits.app_name = APP_NAME;
            traits.min_log_level = ERROR_LOG_LEVEL;
            traits.log_dir = LOG_DIRECTORY;
            setup_started = true;
            api->setup(&traits);
            api->initialize(&traits);
            PINYIN_IME_REQUIRE(api->find_module("octagram") != nullptr, easyvrui::error_key_t::operation_failed, "rime_octagram_module");
            api->deployer_initialize(&traits);
            bool deployed = api->deploy() != False;
            api->join_maintenance_thread();
            PINYIN_IME_REQUIRE(deployed, easyvrui::error_key_t::operation_failed, DEPLOY_OPERATION);
            string schema_path = get_utf8_path(resource_directory / (schema_id + ".schema.yaml"));
            bool schema_deployed = api->deploy_schema(schema_path.c_str()) != False;
            api->join_maintenance_thread();
            PINYIN_IME_REQUIRE(schema_deployed, easyvrui::error_key_t::operation_failed, DEPLOY_SCHEMA_OPERATION);
            create_session(false);
        }

        void create_session(bool use_ascii)
        {
            session = api->create_session();
            PINYIN_IME_REQUIRE(session != 0u, easyvrui::error_key_t::operation_failed, CREATE_SESSION_OPERATION);
            PINYIN_IME_REQUIRE(api->select_schema(session, schema_id.c_str()) != False, easyvrui::error_key_t::operation_failed, SELECT_SCHEMA_OPERATION);
            verify_schema();
            api->set_option(session, ASCII_MODE_OPTION, use_ascii ? True : False);
            PINYIN_IME_REQUIRE((api->get_option(session, ASCII_MODE_OPTION) != False) == use_ascii, easyvrui::error_key_t::operation_failed, SET_ASCII_MODE_OPERATION);
        }

        void release_runtime() noexcept
        {
            if(setup_started)
            {
                try
                {
                    api->join_maintenance_thread();
                }
                catch(...)
                {
                }

                if(session != 0u)
                {
                    try
                    {
                        api->destroy_session(session);
                    }
                    catch(...)
                    {
                    }

                    session = 0u;
                }

                try
                {
                    api->finalize();
                }
                catch(...)
                {
                }

                setup_started = false;
            }

            if(runtime_claimed)
            {
                instance_active.store(false);
                runtime_claimed = false;
            }
        }

        static size_t get_input_position(const string &input, size_t offset)
        {
            PINYIN_IME_REQUIRE(offset <= input.size(), easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
            PINYIN_IME_REQUIRE((offset == input.size()) || (static_cast<uint8_t>(static_cast<uint8_t>(input[offset]) & UTF8_CONTINUATION_MASK) != UTF8_CONTINUATION_PREFIX), easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
            return pinyin_ime_support::convert_str_to_u32str(input.substr(0u, offset)).size();
        }

        void read_candidate_span(input_context_t &result, const RimeContext &context) const
        {
            if(result.candidate_list.empty())
            {
                return;
            }

            auto native_session = rime::Service::instance().GetSession(session);
            PINYIN_IME_REQUIRE(native_session != nullptr, easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
            auto *native_context = native_session->context();
            PINYIN_IME_REQUIRE(native_context != nullptr, easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
            const auto &composition = native_context->composition();

            if(composition.empty() || (composition.back().menu == nullptr))
            {
                return;
            }

            PINYIN_IME_REQUIRE(context.menu.page_size > 0, easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
            size_t page_size = static_cast<size_t>(context.menu.page_size);
            size_t candidate_count = result.candidate_list.size();
            PINYIN_IME_REQUIRE(candidate_count <= page_size, easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
            PINYIN_IME_REQUIRE(result.page <= ((numeric_limits<size_t>::max() - (candidate_count - 1u)) / page_size), easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
            size_t page_start = result.page * page_size;
            const string &input = native_context->input();

            for(size_t index = 0u;index < candidate_count;index++)
            {
                auto candidate = composition.back().GetCandidateAt(page_start + index);
                PINYIN_IME_REQUIRE(candidate != nullptr, easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
                PINYIN_IME_REQUIRE((candidate->start() <= candidate->end()) && (candidate->end() <= input.size()), easyvrui::error_key_t::operation_failed, CANDIDATE_SPAN_OPERATION);
                result.candidate_list[index].input_start = get_input_position(input, candidate->start());
                result.candidate_list[index].input_end = get_input_position(input, candidate->end());
            }
        }

        input_context_t read_context() const
        {
            auto context = create_record<RimeContext>();

            auto release_context = [this](RimeContext *value)
            {
                api->free_context(value);
            };

            unique_ptr<RimeContext, decltype(release_context)> context_guard(&context, release_context);
            PINYIN_IME_REQUIRE(api->get_context(session, &context) != False, easyvrui::error_key_t::operation_failed, GET_CONTEXT_OPERATION);
            input_context_t result;
            string preedit = (context.composition.preedit == nullptr) ? string{} : string(context.composition.preedit);
            PINYIN_IME_REQUIRE(context.composition.cursor_pos >= 0, easyvrui::error_key_t::operation_failed, CURSOR_OPERATION);
            size_t cursor = static_cast<size_t>(context.composition.cursor_pos);
            PINYIN_IME_REQUIRE(cursor <= preedit.size(), easyvrui::error_key_t::operation_failed, CURSOR_OPERATION);
            result.preedit = pinyin_ime_support::convert_str_to_u32str(preedit);
            result.cursor = pinyin_ime_support::convert_str_to_u32str(preedit.substr(0u, cursor)).size();
            PINYIN_IME_REQUIRE((context.menu.page_no >= 0) && (context.menu.num_candidates >= 0), easyvrui::error_key_t::operation_failed, CANDIDATE_OPERATION);
            size_t candidate_count = static_cast<size_t>(context.menu.num_candidates);
            PINYIN_IME_REQUIRE((candidate_count == 0u) || (context.menu.candidates != nullptr), easyvrui::error_key_t::operation_failed, CANDIDATE_OPERATION);
            result.page = static_cast<size_t>(context.menu.page_no);
            result.is_last_page = context.menu.is_last_page != False;
            result.candidate_list.reserve(candidate_count);

            for(size_t index = 0u;index < candidate_count;index++)
            {
                const auto &candidate = context.menu.candidates[index];
                result.candidate_list.push_back(input_candidate_t{get_text(candidate.text), get_text(candidate.comment)});
            }

            read_candidate_span(result, context);

            if(candidate_count == 0u)
            {
                result.is_last_page = true;
            }
            else if((context.menu.highlighted_candidate_index >= 0) && (static_cast<size_t>(context.menu.highlighted_candidate_index) < candidate_count))
            {
                result.selected_candidate = static_cast<size_t>(context.menu.highlighted_candidate_index);
                result.highlight_candidate = true;
            }

            return result;
        }

        u32string read_commit()
        {
            auto commit = create_record<RimeCommit>();

            auto release_commit = [this](RimeCommit *value)
            {
                api->free_commit(value);
            };

            unique_ptr<RimeCommit, decltype(release_commit)> commit_guard(&commit, release_commit);

            if(api->get_commit(session, &commit) == False)
            {
                return {};
            }

            return get_text(commit.text);
        }

    public:
        implementation(const filesystem::path &resource_directory, const filesystem::path &user_directory, const string &schema) : schema_id(schema)
        {
            try
            {
                initialize_runtime(resource_directory, user_directory);
            }
            catch(...)
            {
                release_runtime();
                throw;
            }
        }

        ~implementation()
        {
            release_runtime();
        }

        void set_input(const u32string &input)
        {
            lock_guard lock(api_mutex);
            PINYIN_IME_REQUIRE(input.find(U'\0') == u32string::npos, easyvrui::error_key_t::operation_failed, SET_INPUT_OPERATION);
            string text = pinyin_ime_support::convert_u32str_to_str(input);
            PINYIN_IME_REQUIRE(api->set_input(session, text.c_str()) != False, easyvrui::error_key_t::operation_failed, SET_INPUT_OPERATION);
        }

        bool commit_composition()
        {
            lock_guard lock(api_mutex);
            PINYIN_IME_REQUIRE(api->find_session(session) != False, easyvrui::error_key_t::operation_failed, COMMIT_COMPOSITION_OPERATION);
            return api->commit_composition(session) != False;
        }

        bool process_key(const easyvrui::input_event_t &event)
        {
            auto event_type = event.get_type();
            bool released = event_type == easyvrui::input_event_type_t::key_up;

            if(!released && (event_type != easyvrui::input_event_type_t::key_down))
            {
                return false;
            }

            if(!released && (event.text.size() > 1u))
            {
                return false;
            }

            lock_guard lock(api_mutex);
            auto found = pressed_keycode_map.find(event.key);
            optional<int32_t> keycode = (released && (found != pressed_keycode_map.end())) ? optional<int32_t>{found->second} : get_keycode(event);

            if(!keycode.has_value())
            {
                return false;
            }

            if(released)
            {
                if(found != pressed_keycode_map.end())
                {
                    pressed_keycode_map.erase(found);
                }
            }
            else if(!event.key.empty())
            {
                pressed_keycode_map.insert_or_assign(event.key, keycode.value());
            }

            return api->process_key(session, keycode.value(), get_modifier_mask(event, released)) != False;
        }

        void cancel_modifier_gesture()
        {
            lock_guard lock(api_mutex);
            // A non-printable release clears the pending standalone modifier gesture.
            api->process_key(session, RimeGetKeycodeByName("VoidSymbol"), static_cast<int32_t>(kReleaseMask));
        }

        bool select_candidate(size_t index)
        {
            lock_guard lock(api_mutex);
            auto context = read_context();

            if(index >= context.candidate_list.size())
            {
                return false;
            }

            return api->select_candidate_on_current_page(session, index) != False;
        }

        bool change_page(bool backward)
        {
            lock_guard lock(api_mutex);
            auto context = read_context();

            if(context.candidate_list.empty() || (backward ? (context.page == 0u) : context.is_last_page))
            {
                return false;
            }

            return api->change_page(session, backward ? True : False) != False;
        }

        input_context_t get_context() const
        {
            lock_guard lock(api_mutex);
            return read_context();
        }

        u32string get_commit()
        {
            lock_guard lock(api_mutex);
            u32string result = move(commit_buffer);
            commit_buffer.clear();
            result += read_commit();
            return result;
        }

        bool sync_user_data()
        {
            lock_guard lock(api_mutex);

            if(!pressed_keycode_map.empty() || !read_context().preedit.empty())
            {
                return false;
            }

            bool use_ascii = api->get_option(session, ASCII_MODE_OPTION) != False;
            commit_buffer += read_commit();
            bool destroyed = api->destroy_session(session) != False;
            PINYIN_IME_REQUIRE(destroyed, easyvrui::error_key_t::operation_failed, DESTROY_SESSION_OPERATION);
            session = 0u;
            bool result = api->sync_user_data() != False;

            if(!result)
            {
                api->join_maintenance_thread();
                result = api->sync_user_data() != False;
            }

            api->join_maintenance_thread();
            create_session(use_ascii);
            return result;
        }

        void clear_composition()
        {
            lock_guard lock(api_mutex);
            api->clear_composition(session);
        }

        void set_ascii_mode(bool value)
        {
            lock_guard lock(api_mutex);
            api->set_option(session, ASCII_MODE_OPTION, value ? True : False);
            PINYIN_IME_REQUIRE((api->get_option(session, ASCII_MODE_OPTION) != False) == value, easyvrui::error_key_t::operation_failed, SET_ASCII_MODE_OPERATION);
        }

        bool get_ascii_mode() const
        {
            lock_guard lock(api_mutex);
            return api->get_option(session, ASCII_MODE_OPTION) != False;
        }
};

rime_engine::rime_engine(const filesystem::path &resource_directory, const filesystem::path &user_directory, const string &schema_id) : state(make_unique<implementation>(resource_directory, user_directory, schema_id))
{
}

rime_engine::~rime_engine() = default;

void rime_engine::set_input(const u32string &input)
{
    state->set_input(input);
}

bool rime_engine::commit_composition()
{
    return state->commit_composition();
}

bool rime_engine::process_key(const easyvrui::input_event_t &event)
{
    return state->process_key(event);
}

void rime_engine::cancel_modifier_gesture()
{
    state->cancel_modifier_gesture();
}

bool rime_engine::select_candidate(size_t index)
{
    return state->select_candidate(index);
}

bool rime_engine::change_page(bool backward)
{
    return state->change_page(backward);
}

input_context_t rime_engine::get_context() const
{
    return state->get_context();
}

u32string rime_engine::get_commit()
{
    return state->get_commit();
}

bool rime_engine::sync_user_data()
{
    return state->sync_user_data();
}

void rime_engine::clear_composition()
{
    state->clear_composition();
}

void rime_engine::set_ascii_mode(bool value)
{
    state->set_ascii_mode(value);
}

bool rime_engine::get_ascii_mode() const
{
    return state->get_ascii_mode();
}