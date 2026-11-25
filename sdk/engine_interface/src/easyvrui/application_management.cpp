#include "application_management.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/common/require.h"
#include "easyvrui/application.h"
#include "client/connection.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "core/ui_runtime.h"
#include "driver/process/application_environment.h"
#include "driver/process/process_launcher.h"
#include "driver/image/image_decoder.h"
#include "driver/shell/shell_management.h"
#include "drawing_image.h"
#include "serialization/protocol_key.h"
#include <json.hpp>
#include <exception>
#include <functional>
#include <filesystem>
#include <map>
#include <mutex>
#include <fstream>
#include <algorithm>
#include <array>
#include <cwctype>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

using namespace std;

namespace easyvrui
{
    static constexpr wchar_t PYTHON_INTERPRETER_DEFAULT_NAME[] = L"python.exe";
    static constexpr wchar_t PYTHON_BYTECODE_ENVIRONMENT_NAME[] = L"PYTHONDONTWRITEBYTECODE";
    static constexpr wchar_t PYTHON_NATIVE_DIR_ENVIRONMENT_NAME[] = L"EASYVRUI_NATIVE_DIR";
    static constexpr wchar_t PYTHON_MODULE_PATH_ENVIRONMENT_NAME[] = L"PYTHONPATH";
    static constexpr wchar_t PYTHON_DISABLE_BYTECODE_VALUE[] = L"1";
    static constexpr char32_t PYTHON_BYTECODE_FLAG[] = U"-B";
    using file_revision_type = pair<uintmax_t, filesystem::file_time_type>;

    static optional<file_revision_type> get_file_revision(const filesystem::path &path)
    {
        error_code error;
        uintmax_t size = filesystem::file_size(path, error);

        if(error)
        {
            return {};
        }

        auto modified = filesystem::last_write_time(path, error);
        return error ? optional<file_revision_type>{} : file_revision_type{size, modified};
    }

    static application_entry_t parse_application_entry(const filesystem::path &manifest_path, const u32string &language)
    {
        filesystem::path absolute_manifest = filesystem::absolute(manifest_path).lexically_normal();
        wstring extension = absolute_manifest.extension().wstring();

        transform(extension.begin(), extension.end(), extension.begin(), [](wchar_t value)
        {
            return static_cast<wchar_t>(towlower(value));
        });

        REQUIRE(extension == L".easyvrui", error_key_t::operation_failed);
        ifstream source(absolute_manifest, ios::binary);
        REQUIRE(source.is_open(), error_key_t::operation_failed);
        json description = json::parse(source);
        REQUIRE(description.is_object(), error_key_t::operation_failed);
        static constexpr array MANIFEST_FIELD_LIST{string_view{"id"}, string_view{"name"}, string_view{"type"}, string_view{"icon"}, string_view{"launch"}};

        for(const auto &field : description.items())
        {
            REQUIRE(ranges::find(MANIFEST_FIELD_LIST, string_view(field.key())) != MANIFEST_FIELD_LIST.end(), error_key_t::operation_failed);
        }

        REQUIRE(description.contains("name") && description.at("name").is_object(), error_key_t::operation_failed);
        REQUIRE(description.contains("launch") && description.at("launch").is_object(), error_key_t::operation_failed);
        const json &launch = description.at("launch");

        auto read_text = [](const json &value, bool allow_empty = false)
        {
            REQUIRE(value.is_string(), error_key_t::operation_failed);
            string text = value.get<string>();
            REQUIRE((allow_empty || !text.empty()) && (text.find('\0') == string::npos), error_key_t::operation_failed);
            convert_str_to_u32str(text);
            return text;
        };

        auto normalize_language = [](string text)
        {
            REQUIRE(!text.empty(), error_key_t::operation_failed);

            for(char &value : text)
            {
                if(value == '_')
                {
                    value = '-';
                }
                else if((value >= 'A') && (value <= 'Z'))
                {
                    value = static_cast<char>((value - 'A') + 'a');
                }

                REQUIRE((((value >= 'a') && (value <= 'z')) || ((value >= '0') && (value <= '9'))) || (value == '-'), error_key_t::operation_failed);
            }

            REQUIRE(((text.front() != '-') && (text.back() != '-')) && (text.find("--") == string::npos), error_key_t::operation_failed);
            return text;
        };

        map<string, u32string> name_map;

        for(const auto &[key, value] : description.at("name").items())
        {
            REQUIRE(name_map.emplace(normalize_language(key), convert_str_to_u32str(read_text(value))).second, error_key_t::operation_failed);
        }

        REQUIRE(name_map.contains("en"), error_key_t::operation_failed);
        string preference = normalize_language(language.empty() ? get_preferred_ui_language() : convert_u32str_to_str(language));
        auto selected = name_map.end();

        while(!preference.empty())
        {
            selected = name_map.find(preference);

            if(selected != name_map.end())
            {
                break;
            }

            auto separator = preference.rfind('-');
            preference = (separator == string::npos) ? string{} : preference.substr(0u, separator);
        }

        auto resolve_path = [&absolute_manifest, &read_text](const json &value)
        {
            string text = read_text(value);
            u8string encoded(reinterpret_cast<const char8_t *>(text.data()), text.size());
            filesystem::path path(encoded);
            return (path.is_absolute() ? path : (absolute_manifest.parent_path() / path)).lexically_normal();
        };

        application_entry_t result;
        result.id = description.contains("id") ? convert_str_to_u32str(read_text(description.at("id"))) : absolute_manifest.stem().u32string();
        result.name = (selected == name_map.end()) ? name_map.at("en") : selected->second;
        REQUIRE(!result.id.empty(), error_key_t::operation_failed);

        if(description.contains("type"))
        {
            string type = read_text(description.at("type"));

            if(type == "application")
            {
                result.type = application_type_t::application;
            }
            else if(type == "ime")
            {
                result.type = application_type_t::ime;
            }
            else if(type == "layout")
            {
                result.type = application_type_t::layout;
            }
            else
            {
                REQUIRE(type == "desktop", error_key_t::operation_failed);
                result.type = application_type_t::desktop;
            }
        }

        REQUIRE(launch.contains("runtime"), error_key_t::operation_failed);
        string runtime = read_text(launch.at("runtime"));
        REQUIRE((runtime == "native") || (runtime == "python"), error_key_t::operation_failed);
        result.runtime = (runtime == "python") ? application_runtime_t::python : application_runtime_t::native;

        if(auto value = launch.find("run_as_administrator"); value != launch.end())
        {
            REQUIRE(value->is_boolean(), error_key_t::operation_failed);
            result.run_as_administrator = value->get<bool>();
        }

        if(result.runtime == application_runtime_t::python)
        {
            static constexpr array PYTHON_FIELD_LIST{string_view{"runtime"}, string_view{"script"}, string_view{"argument_list"}, string_view{"run_as_administrator"}};

            for(const auto &field : launch.items())
            {
                REQUIRE(ranges::find(PYTHON_FIELD_LIST, string_view(field.key())) != PYTHON_FIELD_LIST.end(), error_key_t::operation_failed);
            }

            REQUIRE(launch.contains("script"), error_key_t::operation_failed);
            result.script = resolve_path(launch.at("script"));
            result.executable = filesystem::path(PYTHON_INTERPRETER_DEFAULT_NAME);
        }
        else
        {
            static constexpr array NATIVE_FIELD_LIST{string_view{"runtime"}, string_view{"executable"}, string_view{"argument_list"}, string_view{"run_as_administrator"}};

            for(const auto &field : launch.items())
            {
                REQUIRE(ranges::find(NATIVE_FIELD_LIST, string_view(field.key())) != NATIVE_FIELD_LIST.end(), error_key_t::operation_failed);
            }

            REQUIRE(launch.contains("executable"), error_key_t::operation_failed);
            result.executable = resolve_path(launch.at("executable"));
        }

        if(description.contains("icon"))
        {
            const json &icon = description.at("icon");
            REQUIRE(icon.is_object() && (icon.size() == 1u), error_key_t::operation_failed);

            if(icon.contains("path"))
            {
                result.icon_path = resolve_path(icon.at("path"));
            }
            else
            {
                REQUIRE(icon.contains("base64"), error_key_t::operation_failed);
                result.icon_data = decode_base64(read_text(icon.at("base64")));
                REQUIRE(!result.icon_data.empty(), error_key_t::operation_failed);
            }
        }

        if(launch.contains("argument_list"))
        {
            REQUIRE(launch.at("argument_list").is_array(), error_key_t::operation_failed);

            for(const auto &argument : launch.at("argument_list"))
            {
                result.argument_list.push_back(convert_str_to_u32str(read_text(argument, true)));
            }
        }

        return result;
    }

    uint32_t launch_application(const filesystem::path &manifest_path, const vector<u32string> &extra_argument_list, bool run_as_administrator)
    {
        application_entry_t entry = read_application_entry(manifest_path);
        bool need_administrator = run_as_administrator || entry.run_as_administrator;
        REQUIRE(!need_administrator || get_is_administrator(), error_key_t::administrator_privilege_required);
        vector<u32string> argument_list = entry.argument_list;
        argument_list.insert(argument_list.end(), extra_argument_list.begin(), extra_argument_list.end());

        auto is_remote_argument = [](u32string_view argument)
        {
            static constexpr u32string_view REMOTE_ARGUMENT_LIST[] = {U"--easyvrui-host=", U"--easyvrui-port=", U"--easyvrui-access-credential=", U"--easyvrui-public-key-fingerprint="};

            return ranges::any_of(REMOTE_ARGUMENT_LIST, [argument](u32string_view prefix)
            {
                return argument.starts_with(prefix);
            });
        };

        if(!ranges::any_of(argument_list, [&is_remote_argument](const u32string &argument)
        {
            return is_remote_argument(argument);

        }))
        {
            for(const auto &argument : get_command_argument_list())
            {
                auto value = convert_wstr_to_u32str(argument);

                if(is_remote_argument(value))
                {
                    argument_list.push_back(move(value));
                }
            }
        }

        process_launch_option_t option;
        option.run_as_administrator = need_administrator;
        option.working_directory = filesystem::absolute(manifest_path).lexically_normal().parent_path();
        REQUIRE(filesystem::is_directory(option.working_directory), error_key_t::operation_failed);
        filesystem::path program = entry.executable;

        if(entry.runtime == application_runtime_t::python)
        {
            REQUIRE(filesystem::is_regular_file(entry.script), error_key_t::operation_failed);
            vector<u32string> python_argument_list{PYTHON_BYTECODE_FLAG, entry.script.u32string()};
            python_argument_list.insert(python_argument_list.end(), argument_list.begin(), argument_list.end());
            option.environment_list.push_back({PYTHON_BYTECODE_ENVIRONMENT_NAME, PYTHON_DISABLE_BYTECODE_VALUE});
            auto framework_directory = get_framework_directory();
            auto installation = get_installation_directory(option.working_directory);

            if(installation.empty())
            {
                installation = get_installation_directory(framework_directory);
            }

            if(!installation.empty())
            {
                framework_directory = installation / "sdk/api/python";
                REQUIRE(filesystem::is_regular_file(framework_directory / "easyvrui/__init__.py"), error_key_t::operation_failed);
                wstring path = framework_directory.native();
                auto inherited = get_environment_variable(PYTHON_MODULE_PATH_ENVIRONMENT_NAME);

                if(!inherited.empty())
                {
                    path += L';';
                    path += inherited;
                }

                option.environment_list.push_back({PYTHON_MODULE_PATH_ENVIRONMENT_NAME, move(path)});
            }

            option.environment_list.push_back({PYTHON_NATIVE_DIR_ENVIRONMENT_NAME, framework_directory.native()});
            return launch_process(program, python_argument_list, option);
        }

        return launch_process(entry.executable, argument_list, option);
    }

    application_entry_t read_application_entry(const filesystem::path &manifest_path, const u32string &language)
    {
        static constexpr size_t MAXIMUM_ENTRY_COUNT = 256u;
        static mutex cache_lock;
        static map<tuple<filesystem::path, u32string, file_revision_type>, application_entry_t> entry_cache;
        auto path = filesystem::absolute(manifest_path).lexically_normal();
        auto revision = get_file_revision(path);
        auto locale = language.empty() ? convert_str_to_u32str(get_preferred_ui_language()) : language;

        if(!revision)
        {
            return parse_application_entry(path, locale);
        }

        auto key = tuple{path, locale, *revision};
        {
            lock_guard guard(cache_lock);

            if(auto found = entry_cache.find(key); found != entry_cache.end())
            {
                return found->second;
            }
        }

        auto entry = parse_application_entry(path, locale);
        lock_guard guard(cache_lock);

        if(entry_cache.size() >= MAXIMUM_ENTRY_COUNT)
        {
            entry_cache.erase(entry_cache.begin());
        }

        return entry_cache.emplace(move(key), move(entry)).first->second;
    }

    void open_system_path(const filesystem::path &path, bool run_as_administrator)
    {
        bool need_administrator = run_as_administrator || get_system_path_requires_administrator(path);
        REQUIRE(!need_administrator || get_is_administrator(), error_key_t::administrator_privilege_required);
        open_process_path(path, need_administrator);
    }

    bool get_is_administrator()
    {
        return get_process_is_administrator();
    }

    static wstring get_lower_extension(const filesystem::path &path)
    {
        auto extension = path.extension().wstring();

        ranges::transform(extension, extension.begin(), [](wchar_t value)
        {
            return static_cast<wchar_t>(towlower(value));
        });

        return extension;
    }

    bool get_has_individual_file_icon(const filesystem::path &path)
    {
        auto extension = get_lower_extension(path);
        static constexpr array EXTENSION_LIST{wstring_view{L".exe"}, wstring_view{L".lnk"}, wstring_view{L".ico"}, wstring_view{L".cur"}, wstring_view{L".ani"}, wstring_view{L".scr"}, wstring_view{L".easyvrui"}};
        return ranges::find(EXTENSION_LIST, wstring_view(extension)) != EXTENSION_LIST.end();
    }

    bool get_system_path_requires_administrator(const filesystem::path &path)
    {
        auto extension = get_lower_extension(path);

        if(extension == L".easyvrui")
        {
            error_code error;
            return !filesystem::is_directory(path, error) && read_application_entry(path).run_as_administrator;
        }

        if((extension != L".exe") && (extension != L".lnk"))
        {
            return false;
        }

        static constexpr size_t MAXIMUM_ENTRY_COUNT = 512u;
        static mutex cache_lock;
        static map<pair<filesystem::path, file_revision_type>, bool> badge_cache;
        auto normalized = filesystem::absolute(path).lexically_normal();
        auto revision = get_file_revision(normalized);

        if(!revision)
        {
            return false;
        }

        auto key = pair{normalized, *revision};
        lock_guard guard(cache_lock);

        if(auto found = badge_cache.find(key); found != badge_cache.end())
        {
            return found->second;
        }

        bool value = get_path_requires_administrator(normalized);

        if(badge_cache.size() >= MAXIMUM_ENTRY_COUNT)
        {
            badge_cache.erase(badge_cache.begin());
        }

        return badge_cache.emplace(move(key), value).first->second;
    }

    bool get_file_icon_badge(const filesystem::path &path)
    {
        try
        {
            return ((get_lower_extension(path) == L".easyvrui") || !shell_management::is_remote_icon_path(path)) && get_system_path_requires_administrator(path);
        }
        catch(const exception &)
        {
            return false;
        }
    }

    shared_ptr<drawing_image> get_file_icon(const filesystem::path &source, uint32_t size, bool include_administrator_badge)
    {
        static constexpr uint32_t MAXIMUM_ICON_SIZE = 256u;
        REQUIRE((size > 0u) && (size <= MAXIMUM_ICON_SIZE), error_key_t::invalid_drawing_image);
        auto path = filesystem::absolute(source).lexically_normal();
        bool manifest = get_lower_extension(path) == L".easyvrui";
        bool remote = !manifest && shell_management::is_remote_icon_path(path);

        if(remote || !get_has_individual_file_icon(path))
        {
            return shell_management::load_file_icon(path, size);
        }

        auto revision = get_file_revision(path);

        if(!revision)
        {
            error_code error;
            return (manifest && !filesystem::is_directory(path, error)) ? nullptr : shell_management::load_file_icon(path, size);
        }

        try
        {
            static constexpr size_t MAXIMUM_ENTRY_COUNT = 512u;
            static mutex cache_lock;
            static map<tuple<filesystem::path, file_revision_type, optional<file_revision_type>, uint32_t, bool>, shared_ptr<drawing_image>> icon_cache;
            optional<application_entry_t> entry;
            optional<file_revision_type> external_revision;

            if(manifest)
            {
                entry = read_application_entry(path);

                if(!entry->icon_path.empty())
                {
                    external_revision = get_file_revision(entry->icon_path);
                }
            }

            auto key = tuple{path, *revision, external_revision, size, include_administrator_badge};
            {
                lock_guard guard(cache_lock);

                if(auto found = icon_cache.find(key); found != icon_cache.end())
                {
                    return found->second;
                }
            }

            shared_ptr<drawing_image> image;

            if(entry)
            {
                auto artwork = entry->icon_data.empty() ? (entry->icon_path.empty() ? nullptr : drawing_image::load_file(entry->icon_path)) : drawing_image::load_memory(entry->icon_data);
                image = artwork ? image_decoder::render_file_icon(*artwork, size, include_administrator_badge && entry->run_as_administrator) : nullptr;
            }
            else
            {
                image = (get_lower_extension(path) == L".ico") ? drawing_image::load_file(path) : nullptr;
                image = image ? image_decoder::render_file_icon(*image, size, false) : shell_management::load_file_icon(path, size);

                if((image && include_administrator_badge) && get_file_icon_badge(path))
                {
                    image = image_decoder::render_file_icon(*image, size, true);
                }
            }

            lock_guard guard(cache_lock);

            if(icon_cache.size() >= MAXIMUM_ENTRY_COUNT)
            {
                icon_cache.erase(icon_cache.begin());
            }

            return icon_cache.emplace(move(key), move(image)).first->second;
        }
        catch(const exception &)
        {
            return {};
        }
    }

    shared_ptr<drawing_image> get_system_file_icon(int32_t index, uint32_t size, bool administrator_badge)
    {
        return shell_management::load_system_file_icon(index, size, administrator_badge);
    }

    system_file_info_t get_system_file_info(const filesystem::path &path, bool directory, uint32_t size)
    {
        return shell_management::load_system_file_info(path, directory, size);
    }

    void refresh_system_icon_cache()
    {
        shell_management::refresh_system_icon_cache();
    }

    shared_ptr<drawing_image> get_default_file_icon(bool directory, bool drive, uint32_t size, bool administrator_badge)
    {
        static constexpr uint32_t MAXIMUM_ICON_SIZE = 256u;
        REQUIRE((size > 0u) && (size <= MAXIMUM_ICON_SIZE), error_key_t::invalid_drawing_image);
        auto icon = shell_management::load_default_file_icon(directory, drive, size);
        return (icon && administrator_badge) ? image_decoder::render_file_icon(*icon, size, true) : icon;
    }

    class application_request
    {
        public:
            static vector<application_snapshot_t> decode_snapshot(const json &value)
            {
                REQUIRE(value.is_array(), error_key_t::operation_failed);
                vector<application_snapshot_t> result;
                result.reserve(value.size());

                for(const auto &item : value)
                {
                    application_snapshot_t application;
                    application.session_id = item.at(get_common_key(common_key_t::session_id)).get<uint64_t>();
                    application.process_id = item.at(get_common_key(common_key_t::process_id)).get<uint32_t>();
                    application.name = convert_str_to_u32str(item.at(get_common_key(common_key_t::name)).get<string>());
                    application.memory_bytes = item.at(get_common_key(common_key_t::memory_bytes)).get<uint64_t>();
                    application.cpu_percent = item.at(get_common_key(common_key_t::cpu_percent)).get<double>();
                    application.gpu_percent = item.at(get_common_key(common_key_t::gpu_percent)).get<double>();

                    for(const auto &window : item.at(get_common_key(common_key_t::window_list)))
                    {
                        application_window_t entry;
                        entry.id = window.at(get_common_key(common_key_t::id)).get<uint64_t>();
                        entry.name = convert_str_to_u32str(window.at(get_common_key(common_key_t::name)).get<string>());
                        entry.title = convert_str_to_u32str(window.at(get_common_key(common_key_t::title)).get<string>());
                        entry.visible = window.at(get_common_key(common_key_t::visible)).get<bool>();
                        application.window_list.push_back(move(entry));
                    }

                    result.push_back(move(application));
                }

                return result;
            }

            static bool decode_result(const json &value)
            {
                REQUIRE(value.is_boolean(), error_key_t::operation_failed);
                return value.get<bool>();
            }

            template <typename value_type, typename decoder_type>
            static void send_request(json message, function<void(value_type, exception_ptr)> completion, decoder_type decoder)
            {
                REQUIRE(static_cast<bool>(completion), error_key_t::callable_required);

                try
                {
                    ui_runtime::get_current().get_connection().send(move(message), [completion, decoder](const json &response)
                    {
                        value_type value{};
                        exception_ptr failure;

                        try
                        {
                            value = decoder(connection::get_response_value(response));
                        }
                        catch(...)
                        {
                            failure = current_exception();
                        }

                        completion(move(value), failure);
                    });
                }
                catch(...)
                {
                    completion(value_type{}, current_exception());
                }
            }
    };

    vector<application_snapshot_t> get_application_snapshot_list()
    {
        json value = ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::application_list)}});
        return application_request::decode_snapshot(value);
    }

    bool terminate_application(uint64_t session_id)
    {
        json value = ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::application_terminate)}, {get_common_key(common_key_t::target_session_id), session_id}});
        REQUIRE(value.is_boolean(), error_key_t::operation_failed);
        return value.get<bool>();
    }

    bool close_application_window(uint64_t session_id, uint64_t window_id)
    {
        json value = ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::application_terminate)}, {get_common_key(common_key_t::target_session_id), session_id}, {get_common_key(common_key_t::window), window_id}});
        REQUIRE(value.is_boolean(), error_key_t::operation_failed);
        return value.get<bool>();
    }

    void request_application_snapshot_list(function<void(vector<application_snapshot_t>, exception_ptr)> completion)
    {
        application_request::send_request<vector<application_snapshot_t>>(json{{get_request_key(request_key_t::op), get_operation_key(operation_key_t::application_list)}}, move(completion), application_request::decode_snapshot);
    }

    void request_terminate_application(uint64_t session_id, function<void(bool, exception_ptr)> completion)
    {
        application_request::send_request<bool>(json{{get_request_key(request_key_t::op), get_operation_key(operation_key_t::application_terminate)}, {get_common_key(common_key_t::target_session_id), session_id}}, move(completion), application_request::decode_result);
    }

    void request_close_application_window(uint64_t session_id, uint64_t window_id, function<void(bool, exception_ptr)> completion)
    {
        application_request::send_request<bool>(json{{get_request_key(request_key_t::op), get_operation_key(operation_key_t::application_terminate)}, {get_common_key(common_key_t::target_session_id), session_id}, {get_common_key(common_key_t::window), window_id}}, move(completion), application_request::decode_result);
    }
}