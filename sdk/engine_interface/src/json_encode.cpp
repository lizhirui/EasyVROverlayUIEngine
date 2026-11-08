#include "json_encode.h"
#include "easyvr/localization/error.h"
#include "easyvr/common/text_encoding.h"
#include <cmath>
#include <unordered_set>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

using namespace std;
using nlohmann::json;

namespace wire
{
    static constexpr size_t JSON_INDENT_WIDTH = 4u;
    static constexpr string_view UTF8_BYTE_ORDER_MARK = "\xef\xbb\xbf";

    static void append_json_value(const json &value, string &result, size_t depth)
    {
        if(value.is_binary())
        {
            result += json(easyvr::encode_base64(value.get_binary())).dump();
            return;
        }

        if(!value.is_structured())
        {
            easyvr::REQUIRE_TRANSPORT(!value.is_number_float() || isfinite(value.get<double>()), easyvr::language_key_t::json_object_required);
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
        easyvr::REQUIRE_TRANSPORT(!text.starts_with(UTF8_BYTE_ORDER_MARK), easyvr::language_key_t::json_object_required);
        vector<unordered_set<string>> object_key_set_list;

        auto result = json::parse(text, [&object_key_set_list](int32_t, json::parse_event_t event, json &value)
        {
            if(event == json::parse_event_t::object_start)
            {
                object_key_set_list.emplace_back();
            }
            else if(event == json::parse_event_t::key)
            {
                easyvr::REQUIRE_TRANSPORT(object_key_set_list.back().insert(value.get<string>()).second, easyvr::language_key_t::json_object_required);
            }
            else if(event == json::parse_event_t::object_end)
            {
                object_key_set_list.pop_back();
            }

            return true;
        });

        easyvr::REQUIRE_TRANSPORT(result.is_object(), easyvr::language_key_t::json_object_required);
        return result;
    }

    uint64_t read_json_unsigned(const json &value, uint64_t maximum)
    {
        easyvr::REQUIRE_TRANSPORT(value.is_number_unsigned(), easyvr::language_key_t::invalid_session);
        uint64_t result = value.get<uint64_t>();
        easyvr::REQUIRE_TRANSPORT(result <= maximum, easyvr::language_key_t::invalid_session);
        return result;
    }
}