#include "json_encode.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <cmath>
#include <unordered_set>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

using namespace std;
using nlohmann::json;
static constexpr size_t JSON_INDENT_WIDTH = 4u;
static constexpr string_view UTF8_BYTE_ORDER_MARK = "\xef\xbb\xbf";

static void append_json_value(const json &value, string &result, size_t depth)
{
    if(value.is_binary())
    {
        result += json(encode_base64(value.get_binary())).dump();
        return;
    }

    if(!value.is_structured())
    {
        REQUIRE(!value.is_number_float() || isfinite(value.get<double>()), error_key_t::finite_number_required);
        result += value.dump();
        return;
    }

    bool object = value.is_object();
    result += object ? '{' : '[';

    if(!value.empty())
    {
        bool first = true;

        for(auto iterator = value.begin();iterator != value.end();iterator++)
        {
            if(!first)
            {
                result += ',';
            }

            first = false;
            result += '\n';
            result.append((depth + size_t{1u}) * JSON_INDENT_WIDTH, ' ');
            const auto &child = iterator.value();

            if(object)
            {
                result += json(iterator.key()).dump();
                result += ':';

                if(child.is_structured() && !child.empty())
                {
                    result += '\n';
                    result.append((depth + size_t{1u}) * JSON_INDENT_WIDTH, ' ');
                }
                else
                {
                    result += ' ';
                }
            }

            append_json_value(child, result, depth + size_t{1u});
        }

        result += '\n';
        result.append(depth * JSON_INDENT_WIDTH, ' ');
    }

    result += object ? '}' : ']';
}

string encode_json(const json &value)
{
    string result;
    append_json_value(value, result, 0u);
    return result;
}

json decode_json(string_view text)
{
    REQUIRE(!text.starts_with(UTF8_BYTE_ORDER_MARK), error_key_t::json_object_required);
    vector<unordered_set<string>> object_key_set_list;

    auto result = json::parse(text, [&object_key_set_list](int32_t, json::parse_event_t event, json &value)
    {
        if(event == json::parse_event_t::object_start)
        {
            object_key_set_list.emplace_back();
        }
        else if(event == json::parse_event_t::key)
        {
            REQUIRE(object_key_set_list.back().insert(value.get<string>()).second, error_key_t::json_object_required);
        }
        else if(event == json::parse_event_t::object_end)
        {
            object_key_set_list.pop_back();
        }

        return true;
    });

    REQUIRE(result.is_object(), error_key_t::json_object_required);
    return result;
}

uint64_t read_json_unsigned(const json &value, uint64_t maximum)
{
    REQUIRE(value.is_number_unsigned(), error_key_t::unsigned_integer_required);
    uint64_t result = value.get<uint64_t>();
    REQUIRE(result <= maximum, error_key_t::unsigned_integer_required);
    return result;
}