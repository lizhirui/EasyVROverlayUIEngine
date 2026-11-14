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

string encode_json(const json &value)
{
    struct encode_frame_t
    {
        const json *value;
        json::const_iterator iterator;
        size_t depth;
        bool object;
        bool first = true;
    };

    string result;
    vector<encode_frame_t> frame_list;

    auto append_value = [&result, &frame_list](const json &item, size_t depth)
    {
        if(item.is_binary())
        {
            result += json(encode_base64(item.get_binary())).dump();
            return;
        }

        if(!item.is_structured())
        {
            REQUIRE(!item.is_number_float() || isfinite(item.get<double>()), error_key_t::finite_number_required);
            result += item.dump();
            return;
        }

        bool object = item.is_object();
        result += object ? '{' : '[';

        if(!item.empty())
        {
            frame_list.push_back(encode_frame_t{&item, item.begin(), depth, object});
        }
        else
        {
            result += object ? '}' : ']';
        }
    };

    append_value(value, 0u);

    while(!frame_list.empty())
    {
        auto &frame = frame_list.back();

        if(frame.iterator == frame.value->end())
        {
            result += '\n';
            result.append(frame.depth * JSON_INDENT_WIDTH, ' ');
            result += frame.object ? '}' : ']';
            frame_list.pop_back();
            continue;
        }

        if(!frame.first)
        {
            result += ',';
        }

        frame.first = false;
        result += '\n';
        result.append((frame.depth + size_t{1u}) * JSON_INDENT_WIDTH, ' ');
        auto iterator = frame.iterator;
        frame.iterator++;
        const auto &child = iterator.value();

        if(frame.object)
        {
            result += json(iterator.key()).dump();
            result += ':';

            if(child.is_structured() && !child.empty())
            {
                result += '\n';
                result.append((frame.depth + size_t{1u}) * JSON_INDENT_WIDTH, ' ');
            }
            else
            {
                result += ' ';
            }
        }

        append_value(child, frame.depth + size_t{1u});
    }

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