#include "text_engine.h"
#include "easyvrui/common/require.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/localization/error.h"
#include <uni_algo/ranges_grapheme.h>
#include <Windows.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <iterator>
#include <limits>
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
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
        static constexpr size_t MAXIMUM_FORMAT_COUNT = 128u;
        mutex state_mutex;
        ComPtr<IDWriteFactory> factory;
        map<tuple<u32string, uint64_t, bool, bool>, ComPtr<IDWriteTextFormat>> format_cache;
        using layout_key_t = tuple<u32string, u32string, uint64_t, bool, bool>;

        struct layout_t
        {
            ComPtr<IDWriteTextLayout> value;
            wstring utf16;
            optional<double> width;
            vector<uint64_t> unit_offset_list;
            vector<uint64_t> boundary_list;
        };

        static constexpr size_t MAXIMUM_LAYOUT_GENERATION_COUNT = 2048u;
        static constexpr size_t MAXIMUM_BOUNDARY_GENERATION_COUNT = 1024u;
        static constexpr size_t MAXIMUM_CACHED_TEXT_LENGTH = 4096u;
        array<map<layout_key_t, layout_t, less<>>, 2u> layout_cache;
        array<map<u32string, vector<uint64_t>, less<>>, 2u> boundary_cache;
        layout_t transient_layout;

        static void check_result_condition(HRESULT result, string_view expression, const source_location &location = source_location::current())
        {
            if(FAILED(result))
            {
                throw easyvrui::localized_runtime_error(easyvrui::language_key_t::operation_failed, vector<string>{to_string(static_cast<int32_t>(result)), string(expression)}, location, (("SUCCEEDED(" + string(expression)) + ")"));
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
                    throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::invalid_utf32_scalar);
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

        static vector<uint64_t> get_boundary_list(u32string_view text, const wstring &utf16, vector<uint64_t> &offset_list)
        {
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
            size_t codepoint = 0u;
            auto segment_list = una::ranges::grapheme::utf16_view{utf16};

            for(auto segment : segment_list)
            {
                unit_count += static_cast<uint64_t>(segment.size());

                while(offset_list[codepoint] < unit_count)
                {
                    codepoint++;
                }

                result.push_back(static_cast<uint64_t>(codepoint));
            }

            return result;
        }

        static vector<uint64_t> get_boundary_list(u32string_view text)
        {
            wstring utf16 = convert_text(text);
            vector<uint64_t> offset_list;
            return get_boundary_list(text, utf16, offset_list);
        }

        layout_t &get_layout(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic)
        {
            easyvrui::REQUIRE(size > 0u, easyvrui::error_key_t::font_size_invalid);
            auto layout_key = make_tuple(text, family, size, bold, italic);
            auto &current = layout_cache.front();
            auto &previous = layout_cache.back();
            auto found_layout = current.find(layout_key);

            if(found_layout != current.end())
            {
                return found_layout->second;
            }

            if(auto found = previous.find(layout_key); found != previous.end())
            {
                auto entry = previous.extract(found);

                if(current.size() >= MAXIMUM_LAYOUT_GENERATION_COUNT)
                {
                    current.swap(previous);
                    current.clear();
                }

                return current.insert(move(entry)).position->second;
            }

            auto key = make_tuple(u32string(family), size, bold, italic);
            auto found = format_cache.find(key);

            if(found == format_cache.end())
            {
                ComPtr<IDWriteTextFormat> format;
                auto font_family = convert_text(family);
                CHECK_RESULT(factory->CreateTextFormat(font_family.c_str(), nullptr, bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, static_cast<float>(size), L"", format.GetAddressOf()));
                CHECK_RESULT(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));

                if(format_cache.size() >= MAXIMUM_FORMAT_COUNT)
                {
                    format_cache.clear();
                }

                found = format_cache.emplace(move(key), move(format)).first;
            }

            auto utf16 = convert_text(text);

            if(utf16.size() > static_cast<size_t>(numeric_limits<uint32_t>::max()))
            {
                throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::invalid_frame_length);
            }

            ComPtr<IDWriteTextLayout> layout;
            CHECK_RESULT(factory->CreateTextLayout(utf16.c_str(), static_cast<uint32_t>(utf16.size()), found->second.Get(), numeric_limits<float>::max(), numeric_limits<float>::max(), layout.GetAddressOf()));
            layout_t entry{move(layout), move(utf16), {}, {}, {}};

            if((text.size() > MAXIMUM_CACHED_TEXT_LENGTH) || (family.size() > MAXIMUM_CACHED_TEXT_LENGTH))
            {
                transient_layout = move(entry);
                return transient_layout;
            }

            if(current.size() >= MAXIMUM_LAYOUT_GENERATION_COUNT)
            {
                current.swap(previous);
                current.clear();
            }

            return current.emplace(layout_key_t{u32string(text), u32string(family), size, bold, italic}, move(entry)).first->second;
        }

        static void update_boundary_list(layout_t &layout, u32string_view text)
        {
            if(layout.boundary_list.empty())
            {
                vector<uint64_t> unit_offset_list;
                auto boundary_list = get_boundary_list(text, layout.utf16, unit_offset_list);
                layout.unit_offset_list = move(unit_offset_list);
                layout.boundary_list = move(boundary_list);
            }
        }

    public:
        implementation()
        {
            CHECK_RESULT(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(factory.GetAddressOf())));
        }

        static u32string get_family_name(IDWriteFontFamily &family)
        {
            ComPtr<IDWriteLocalizedStrings> name_list;
            CHECK_RESULT(family.GetFamilyNames(name_list.GetAddressOf()));
            wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
            uint32_t index = 0u;
            BOOL exists = FALSE;

            if(GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH) != 0)
            {
                CHECK_RESULT(name_list->FindLocaleName(locale, &index, &exists));
            }

            if(exists == FALSE)
            {
                CHECK_RESULT(name_list->FindLocaleName(L"en-us", &index, &exists));
            }

            if(exists == FALSE)
            {
                index = 0u;
            }

            uint32_t length = 0u;
            CHECK_RESULT(name_list->GetStringLength(index, &length));
            wstring result(static_cast<size_t>(length) + size_t{1u}, L'\0');
            CHECK_RESULT(name_list->GetString(index, result.data(), length + uint32_t{1u}));
            result.resize(length);
            return easyvrui::convert_wstr_to_u32str(result);
        }

        vector<u32string> get_system_font_family_list()
        {
            ComPtr<IDWriteFontCollection> collection;
            CHECK_RESULT(factory->GetSystemFontCollection(collection.GetAddressOf(), TRUE));
            vector<u32string> result;

            for(uint32_t index = 0u;index < collection->GetFontFamilyCount();index++)
            {
                ComPtr<IDWriteFontFamily> family;
                CHECK_RESULT(collection->GetFontFamily(index, family.GetAddressOf()));
                result.push_back(get_family_name(*family.Get()));
            }

            sort(result.begin(), result.end());
            result.erase(unique(result.begin(), result.end()), result.end());
            return result;
        }

        optional<u32string> get_system_font_family_name(u32string_view family)
        {
            wstring name = convert_text(family);

            while(!name.empty() && (iswspace(static_cast<wint_t>(name.back())) != 0))
            {
                name.pop_back();
            }

            size_t first = 0u;

            while((first < name.size()) && (iswspace(static_cast<wint_t>(name[first])) != 0))
            {
                first++;
            }

            if((first == name.size()) || (name.find(L'\0') != wstring::npos))
            {
                return nullopt;
            }

            name.erase(0u, first);
            ComPtr<IDWriteFontCollection> collection;
            CHECK_RESULT(factory->GetSystemFontCollection(collection.GetAddressOf(), TRUE));
            uint32_t index = 0u;
            BOOL exists = FALSE;
            CHECK_RESULT(collection->FindFamilyName(name.c_str(), &index, &exists));

            if(exists == FALSE)
            {
                return nullopt;
            }

            ComPtr<IDWriteFontFamily> item;
            CHECK_RESULT(collection->GetFontFamily(index, item.GetAddressOf()));
            return get_family_name(*item.Get());
        }

        bool is_font_size_supported(uint64_t size)
        {
            if(size == 0u)
            {
                return false;
            }

            ComPtr<IDWriteTextFormat> format;
            HRESULT result = factory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, static_cast<float>(size), L"", format.GetAddressOf());

            if(FAILED(result))
            {
                return false;
            }

            ComPtr<IDWriteTextLayout> layout;
            result = factory->CreateTextLayout(L"Mg", 2u, format.Get(), numeric_limits<float>::max(), numeric_limits<float>::max(), layout.GetAddressOf());
            DWRITE_TEXT_METRICS metric{};

            if(FAILED(result) || FAILED(layout->GetMetrics(&metric)))
            {
                return false;
            }

            double maximum = static_cast<double>(numeric_limits<uint64_t>::max());
            return (isfinite(metric.width) && isfinite(metric.height)) && ((static_cast<double>(metric.width) < maximum) && (static_cast<double>(metric.height) < maximum));
        }

        double measure(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic)
        {
            lock_guard lock(state_mutex);
            auto &layout = get_layout(text, family, size, bold, italic);

            if(!layout.width)
            {
                DWRITE_TEXT_METRICS metric{};
                CHECK_RESULT(layout.value->GetMetrics(&metric));
                layout.width = static_cast<double>(metric.widthIncludingTrailingWhitespace);
            }

            return *layout.width;
        }

        double get_caret_offset(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, uint64_t position)
        {
            if(text.empty())
            {
                return 0.0;
            }

            lock_guard lock(state_mutex);
            auto &layout = get_layout(text, family, size, bold, italic);
            update_boundary_list(layout, text);
            bool at_end = position >= text.size();
            size_t offset = at_end ? (text.size() - size_t{1u}) : static_cast<size_t>(position);
            float left = 0.0f;
            float top = 0.0f;
            DWRITE_HIT_TEST_METRICS metric{};
            CHECK_RESULT(layout.value->HitTestTextPosition(static_cast<uint32_t>(layout.unit_offset_list[offset]), at_end ? TRUE : FALSE, &left, &top, &metric));
            return static_cast<double>(left);
        }

        vector<pair<double, double>> get_selection_span_list(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, uint64_t start, uint64_t end)
        {
            lock_guard lock(state_mutex);
            auto &layout = get_layout(text, family, size, bold, italic);
            update_boundary_list(layout, text);
            uint32_t first = static_cast<uint32_t>(layout.unit_offset_list.at(static_cast<size_t>(start)));
            uint32_t length = static_cast<uint32_t>(layout.unit_offset_list.at(static_cast<size_t>(end))) - first;
            array<DWRITE_HIT_TEST_METRICS, 1u> buffer{};
            vector<DWRITE_HIT_TEST_METRICS> metric_list;
            auto metric = buffer.data();
            uint32_t count = 0u;
            HRESULT result = layout.value->HitTestTextRange(first, length, 0.0f, 0.0f, metric, static_cast<uint32_t>(buffer.size()), &count);

            if(result == E_NOT_SUFFICIENT_BUFFER)
            {
                metric_list.resize(count);
                metric = metric_list.data();
                result = layout.value->HitTestTextRange(first, length, 0.0f, 0.0f, metric, count, &count);
            }

            CHECK_RESULT(result);
            vector<pair<double, double>> span_list;
            span_list.reserve(count);

            for(uint32_t index = 0u;index < count;index++)
            {
                span_list.emplace_back(static_cast<double>(metric[index].left), static_cast<double>(metric[index].width));
            }

            return span_list;
        }

        uint64_t get_text_index(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, double x)
        {
            easyvrui::REQUIRE(isfinite(x), easyvrui::error_key_t::finite_number_required);
            lock_guard lock(state_mutex);
            auto &layout = get_layout(text, family, size, bold, italic);
            update_boundary_list(layout, text);
            BOOL trailing = FALSE;
            BOOL inside = FALSE;
            DWRITE_HIT_TEST_METRICS text_metric{};
            double clipped_x = clamp(x, 0.0, static_cast<double>(numeric_limits<float>::max()));
            CHECK_RESULT(layout.value->HitTestPoint(static_cast<float>(clipped_x), 0.0f, &trailing, &inside, &text_metric));
            uint64_t unit_count = static_cast<uint64_t>(text_metric.textPosition);

            if(trailing != FALSE)
            {
                unit_count += static_cast<uint64_t>(text_metric.length);
            }

            auto unit_found = lower_bound(layout.unit_offset_list.begin(), layout.unit_offset_list.end(), unit_count);
            size_t codepoint = static_cast<size_t>(distance(layout.unit_offset_list.begin(), unit_found));

            if(((trailing == FALSE) && (unit_found != layout.unit_offset_list.begin())) && ((unit_found == layout.unit_offset_list.end()) || ((*unit_found) != unit_count)))
            {
                codepoint--;
            }

            auto found = lower_bound(layout.boundary_list.begin(), layout.boundary_list.end(), static_cast<uint64_t>(codepoint));

            if(trailing != FALSE)
            {
                return (found == layout.boundary_list.end()) ? layout.boundary_list.back() : (*found);
            }

            if((found == layout.boundary_list.end()) || (((*found) != codepoint) && (found != layout.boundary_list.begin())))
            {
                found--;
            }

            return *found;
        }

        vector<uint64_t> get_grapheme_boundary_list(u32string_view text)
        {
            if(text.size() > MAXIMUM_CACHED_TEXT_LENGTH)
            {
                return get_boundary_list(text);
            }

            lock_guard lock(state_mutex);
            auto &current = boundary_cache.front();
            auto &previous = boundary_cache.back();

            if(auto found = current.find(text); found != current.end())
            {
                return found->second;
            }

            if(auto found = previous.find(text); found != previous.end())
            {
                auto entry = previous.extract(found);

                if(current.size() >= MAXIMUM_BOUNDARY_GENERATION_COUNT)
                {
                    current.swap(previous);
                    current.clear();
                }

                return current.insert(move(entry)).position->second;
            }

            auto boundary_list = get_boundary_list(text);

            if(current.size() >= MAXIMUM_BOUNDARY_GENERATION_COUNT)
            {
                current.swap(previous);
                current.clear();
            }

            return current.emplace(u32string(text), move(boundary_list)).first->second;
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

double text_engine::get_caret_offset(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, uint64_t position)
{
    return state->get_caret_offset(text, family, size, bold, italic, position);
}

vector<pair<double, double>> text_engine::get_selection_span_list(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, uint64_t start, uint64_t end)
{
    return state->get_selection_span_list(text, family, size, bold, italic, start, end);
}

uint64_t text_engine::get_text_index(u32string_view text, u32string_view family, uint64_t size, bool bold, bool italic, double x)
{
    return state->get_text_index(text, family, size, bold, italic, x);
}

vector<uint64_t> text_engine::get_grapheme_boundary_list(u32string_view text)
{
    return state->get_grapheme_boundary_list(text);
}

vector<u32string> text_engine::get_system_font_family_list()
{
    implementation engine;
    return engine.get_system_font_family_list();
}

optional<u32string> text_engine::get_system_font_family_name(u32string_view family)
{
    implementation engine;
    return engine.get_system_font_family_name(family);
}

bool text_engine::is_font_size_supported(uint64_t size)
{
    implementation engine;
    return engine.is_font_size_supported(size);
}

#undef CHECK_RESULT