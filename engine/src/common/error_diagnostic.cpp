#include "error_diagnostic.h"
#include <cstdint>
#include <exception>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>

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
                uint32_t scalar = static_cast<uint32_t>(static_cast<uint8_t>(character));

                if((scalar < ASCII_CONTROL_LIMIT) || (scalar == ASCII_DELETE))
                {
                    result += "\\x";
                    result += HEXADECIMAL_DIGIT_TABLE[(scalar >> HEXADECIMAL_DIGIT_SHIFT)];
                    result += HEXADECIMAL_DIGIT_TABLE[(scalar & HEXADECIMAL_DIGIT_MASK)];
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

    bool has_unknown_condition = has_condition && (key == ERROR_KEY_UNKNOWN);
    bool has_key = !key.empty() && !has_unknown_condition;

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

    if(!has_unknown_condition && (!detail.empty() && (detail != key)))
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