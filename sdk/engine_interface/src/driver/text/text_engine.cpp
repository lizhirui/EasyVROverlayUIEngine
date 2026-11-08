#include "text_engine.h"
#include "easyvr/localization/error.h"
#include <uni_algo/ranges_grapheme.h>
#include <Windows.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <source_location>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

using namespace std;
using Microsoft::WRL::ComPtr;

#define CHECK_RESULT(result) check_result_condition((result), #result)

class text_engine::implementation
{
    private:
        static constexpr char32_t BASIC_PLANE_LAST = 0xffffu;
        static constexpr char32_t UNICODE_LAST = 0x10ffffu;
        static constexpr char32_t SURROGATE_FIRST = 0xd800u;
        static constexpr char32_t SURROGATE_LAST = 0xdfffu;
        static constexpr char32_t LOW_SURROGATE_FIRST = 0xdc00u;
        static constexpr char32_t SUPPLEMENTARY_FIRST = 0x10000u;
        static constexpr char32_t SURROGATE_PAYLOAD_MASK = 0x3ffu;
        static constexpr uint32_t SURROGATE_PAYLOAD_BIT_COUNT = 10u;
        mutex state_mutex;
        ComPtr<IDWriteFactory> factory;
        map<tuple<u32string, uint64_t, bool, bool>, ComPtr<IDWriteTextFormat>> format_cache;
        ComPtr<IDWriteTextLayout> cached_layout;
        u32string cached_text;
        tuple<u32string, uint64_t, bool, bool> cached_font;

        static void check_result_condition(HRESULT result, string_view expression, const source_location &location = source_location::current())
        {
            if(FAILED(result))
            {
                throw easyvr::localized_runtime_error(easyvr::language_key_t::operation_failed, vector<string>{to_string(static_cast<int32_t>(result)), string(expression)}, location, (("SUCCEEDED(" + string(expression)) + ")"));
            }
        }

        static wstring convert_text(u32string_view text)
        {
            wstring result;
            result.reserve(text.size());

            for(char32_t value : text)
            {
                if((value > UNICODE_LAST) || ((value >= SURROGATE_FIRST) && (value <= SURROGATE_LAST)))
                {
                    throw easyvr::localized_invalid_argument(easyvr::language_key_t::invalid_utf32_scalar);
                }

                if(value <= BASIC_PLANE_LAST)
                {
                    result.push_back(static_cast<wchar_t>(value));
                }
                else
                {
                    char32_t scalar = value - SUPPLEMENTARY_FIRST;
                    result.push_back(static_cast<wchar_t>(SURROGATE_FIRST + (scalar >> SURROGATE_PAYLOAD_BIT_COUNT)));
                    result.push_back(static_cast<wchar_t>(LOW_SURROGATE_FIRST + (scalar & SURROGATE_PAYLOAD_MASK)));
                }
            }

            return result;
        }

        static vector<uint64_t> get_boundary_list(u32string_view text)
        {
            wstring utf16 = convert_text(text);
            vector<uint64_t> offset_list;
            offset_list.reserve(text.size() + size_t{1u});
            offset_list.push_back(0u);
            uint64_t offset = 0u;

            for(char32_t value : text)
            {
                offset += (value <= BASIC_PLANE_LAST) ? uint64_t{1u} : uint64_t{2u};
                offset_list.push_back(offset);
            }

            vector<uint64_t> result{0u};
            uint64_t unit_count = 0u;
            auto segment_list = una::ranges::grapheme::utf16_view{utf16};

            for(auto segment : segment_list)
            {
                unit_count += static_cast<uint64_t>(segment.size());
                auto found = lower_bound(offset_list.begin(), offset_list.end(), unit_count);
                result.push_back(static_cast<uint64_t>(distance(offset_list.begin(), found)));
            }

            return result;
        }

        ComPtr<IDWriteTextLayout> get_layout(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic)
        {
            auto key = make_tuple(u32string(family), size, bold, italic);

            if((cached_layout && (cached_text == text)) && (cached_font == key))
            {
                return cached_layout;
            }

            auto found = format_cache.find(key);

            if(found == format_cache.end())
            {
                ComPtr<IDWriteTextFormat> format;
                auto font_family = convert_text(family);
                CHECK_RESULT(factory->CreateTextFormat(font_family.c_str(), nullptr, bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, static_cast<float>(size), L"", format.GetAddressOf()));
                CHECK_RESULT(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
                found = format_cache.emplace(move(key), move(format)).first;
            }

            auto utf16 = convert_text(text);

            if(utf16.size() > static_cast<size_t>(numeric_limits<uint32_t>::max()))
            {
                throw easyvr::localized_invalid_argument(easyvr::language_key_t::invalid_frame_length);
            }

            ComPtr<IDWriteTextLayout> layout;
            CHECK_RESULT(factory->CreateTextLayout(utf16.c_str(), static_cast<uint32_t>(utf16.size()), found->second.Get(), numeric_limits<float>::max(), numeric_limits<float>::max(), layout.GetAddressOf()));
            cached_layout = layout;
            cached_text = text;
            cached_font = found->first;
            return layout;
        }

    public:
        implementation()
        {
            CHECK_RESULT(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(factory.GetAddressOf())));
        }

        double measure(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic)
        {
            lock_guard lock(state_mutex);
            auto layout = get_layout(text, family, size, bold, italic);
            DWRITE_TEXT_METRICS text_metric{};
            CHECK_RESULT(layout->GetMetrics(&text_metric));
            return static_cast<double>(text_metric.widthIncludingTrailingWhitespace);
        }

        uint64_t get_text_index(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, double x)
        {
            lock_guard lock(state_mutex);
            auto layout = get_layout(text, family, size, bold, italic);
            BOOL trailing = FALSE;
            BOOL inside = FALSE;
            DWRITE_HIT_TEST_METRICS text_metric{};
            CHECK_RESULT(layout->HitTestPoint(static_cast<float>(max(0.0, x)), 0.0f, &trailing, &inside, &text_metric));
            uint64_t unit_count = static_cast<uint64_t>(text_metric.textPosition);

            if(trailing != FALSE)
            {
                unit_count += static_cast<uint64_t>(text_metric.length);
            }

            uint64_t codepoint = 0u;
            uint64_t offset = 0u;

            for(char32_t value : text)
            {
                if(offset >= unit_count)
                {
                    break;
                }

                offset += (value <= BASIC_PLANE_LAST) ? uint64_t{1u} : uint64_t{2u};
                codepoint++;
            }

            auto boundary_list = get_boundary_list(text);
            auto found = lower_bound(boundary_list.begin(), boundary_list.end(), codepoint);

            if(trailing != FALSE)
            {
                return (found == boundary_list.end()) ? boundary_list.back() : (*found);
            }

            if((found == boundary_list.end()) || (((*found) != codepoint) && (found != boundary_list.begin())))
            {
                found--;
            }

            return *found;
        }

        vector<uint64_t> get_grapheme_boundary_list(u32string_view text)
        {
            return get_boundary_list(text);
        }
};

text_engine::text_engine() : state(make_unique<implementation>())
{
}

text_engine::~text_engine() = default;

double text_engine::measure(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic)
{
    return state->measure(text, family, size, bold, italic);
}

uint64_t text_engine::get_text_index(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, double x)
{
    return state->get_text_index(text, family, size, bold, italic, x);
}

vector<uint64_t> text_engine::get_grapheme_boundary_list(u32string_view text)
{
    return state->get_grapheme_boundary_list(text);
}

#undef CHECK_RESULT