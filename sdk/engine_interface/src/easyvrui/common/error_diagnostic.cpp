#include "error_diagnostic.h"
#include "error.h"
#include "localization/error.h"
#include "localization/language_pack.h"
#include "localization/request_error.h"
#include <cstdint>
#include <exception>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>

namespace easyvrui
{
    using namespace std;

    string error_diagnostic::get_single_line(string_view value)
    {
        string result;
        result.reserve(value.size());

        for(char character : value)
        {
            switch(character)
            {
                case '\r':
                {
                    result += "\\r";
                    break;
                }

                case '\n':
                {
                    result += "\\n";
                    break;
                }

                case '\t':
                {
                    result += "\\t";
                    break;
                }

                default:
                {
                    uint32_t code = static_cast<uint8_t>(character);

                    if((code < CONTROL_CHARACTER_LIMIT) || (code == DELETE_CHARACTER))
                    {
                        result += "\\x";
                        result += HEX_DIGIT_TABLE[(code >> HEX_DIGIT_SHIFT)];
                        result += HEX_DIGIT_TABLE[(code & HEX_DIGIT_MASK)];
                    }
                    else
                    {
                        result += character;
                    }

                    break;
                }
            }
        }

        return result;
    }

    error_diagnostic::error_diagnostic(const source_location &location, string_view condition) : file(location.file_name()), line(location.line()), column(location.column()), function(location.function_name()), condition(condition)
    {
    }

    error_diagnostic::error_diagnostic(string file, uint64_t line, uint64_t column, string function, string condition) : file(move(file)), line(line), column(column), function(move(function)), condition(move(condition))
    {
    }

    error_diagnostic::~error_diagnostic() = default;

    const string &error_diagnostic::get_file() const
    {
        return file;
    }

    uint64_t error_diagnostic::get_line() const
    {
        return line;
    }

    uint64_t error_diagnostic::get_column() const
    {
        return column;
    }

    const string &error_diagnostic::get_function() const
    {
        return function;
    }

    const string &error_diagnostic::get_condition() const
    {
        return condition;
    }

    string error_diagnostic::get_message(string_view key, string_view detail) const
    {
        string result = get_single_line(file.empty() ? string_view(UNKNOWN_FILE) : string_view(file));
        result += ":";
        result += to_string(line);
        result += ":";
        result += to_string(column);
        result += ERROR_SEPARATOR;
        bool has_condition = !condition.empty();

        if(has_condition)
        {
            result += get_single_line(condition);
        }

        bool has_key = !key.empty() && (!has_condition || (key != KEY_UNKNOWN));

        if(has_key)
        {
            if(has_condition)
            {
                result += " ";
            }

            result += "[";
            result += get_single_line(key);
            result += "]";
        }

        if((!detail.empty() && (detail != key)) && (!has_condition || (key != KEY_UNKNOWN)))
        {
            if(has_condition || has_key)
            {
                result += " ";
            }

            result += get_single_line(detail);
        }

        return result;
    }

    error_diagnostic get_error_diagnostic(const exception &error, const source_location &location)
    {
        auto diagnostic = dynamic_cast<const error_diagnostic *>(&error);
        return diagnostic ? *diagnostic : error_diagnostic(location);
    }

    string get_error_message(const exception &error, const source_location &location)
    {
        if(dynamic_cast<const error_diagnostic *>(&error) != nullptr)
        {
            return error.what();
        }

        return error_diagnostic(location).get_message({}, error.what());
    }

    u32string get_user_error_message(string_view key)
    {
        static constexpr pair<string_view, const char32_t *> MESSAGE_LIST[]{{"finite_number_required", U"ui_error_number"}, {"number_required", U"ui_error_number"}, {"unsigned_integer_required", U"ui_error_unsigned"}, {"positive_rect_required", U"ui_error_dimensions"}, {"positive_row_height_required", U"ui_error_dimensions"}, {"positive_tab_size_required", U"ui_error_dimensions"}, {"name_invalid", U"ui_error_name"}, {"duplicate_control_name", U"ui_error_duplicate"}, {"duplicate_tabpage_name", U"ui_error_duplicate"}, {"font_family_invalid", U"ui_error_font"}, {"title_font_family_invalid", U"ui_error_font"}, {"tab_font_family_invalid", U"ui_error_font"}, {"font_size_invalid", U"ui_error_font_size"}, {"title_font_size_invalid", U"ui_error_font_size"}, {"tab_font_size_invalid", U"ui_error_font_size"}, {"physical_scale_invalid", U"ui_error_scale"}, {"curvature_invalid", U"ui_error_curvature"}, {"property_type_mismatch", U"ui_error_invalid_value"}, {"invalid_reference_object", U"ui_error_invalid_value"}, {"position_invalid", U"ui_error_number"}, {"rotation_invalid", U"ui_error_number"}, {"reference_not_tracked", U"ui_error_tracking"}, {"unknown_reference_object", U"ui_error_tracking"}, {"service_request_timeout", U"ui_error_timeout"}, {"heartbeat_timeout", U"ui_error_timeout"}, {"service_startup_timeout", U"ui_error_timeout"}, {"service_disconnected", U"ui_error_connection"}, {"service_connection_failed", U"ui_error_connection"}, {"remote_service_unavailable", U"ui_error_connection"}, {"service_stopped", U"ui_error_connection"}, {"window_render_failed", U"ui_error_render"}, {"process_launch_failed", U"ui_error_launch"}, {"desktop_open_failed", U"ui_error_launch"}, {"invalid_drawing_image", U"ui_error_image"}, {"drawing_image_size_overflow", U"ui_error_image"}, {"invalid_base64", U"ui_error_image"}, {"grid_value_required", U"grid_value_required"}, {"grid_boolean_required", U"grid_boolean_required"}, {"grid_integer_required", U"grid_integer_required"}, {"grid_finite_number_required", U"grid_finite_number_required"}, {"grid_cell_type_mismatch", U"grid_cell_type_mismatch"}, {"grid_provider_read_only", U"grid_cell_read_only"}, {"grid_value_rejected", U"grid_value_rejected"}};
        auto &language = language_pack::get_current();

        for(const auto &[error_key, message_key] : MESSAGE_LIST)
        {
            if(key == error_key)
            {
                return language.get_text(message_key);
            }
        }

        return language.get_text(U"ui_error_generic");
    }

    u32string get_user_error_message(const error_code &error)
    {
        auto &language = language_pack::get_current();

        if(error == errc::permission_denied)
        {
            return language.get_text(U"ui_error_access");
        }

        if((error == errc::no_such_file_or_directory) || (error == errc::not_a_directory))
        {
            return language.get_text(U"ui_error_missing_file");
        }

        if(error == errc::no_space_on_device)
        {
            return language.get_text(U"ui_error_disk_full");
        }

        return language.get_text(U"ui_error_file");
    }

    u32string get_user_error_message(const exception &error)
    {
        if(auto failure = dynamic_cast<const engine_error *>(&error))
        {
            return get_user_error_message(get_language_key(failure->get_key()));
        }

        if(auto failure = dynamic_cast<const request_error *>(&error))
        {
            return get_user_error_message(failure->get_language_key());
        }

        if(auto failure = dynamic_cast<const localized_invalid_argument *>(&error))
        {
            return get_user_error_message(get_language_key(failure->get_language_key()));
        }

        if(auto failure = dynamic_cast<const localized_runtime_error *>(&error))
        {
            return get_user_error_message(get_language_key(failure->get_language_key()));
        }

        if(auto failure = dynamic_cast<const system_error *>(&error))
        {
            return get_user_error_message(failure->code());
        }

        return get_user_error_message();
    }
}