#include "japanese_composer.h"
#include "application_support.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std;

class japanese_composer::implementation
{
    private:
        struct roman_rule_t
        {
            u32string output;
            u32string pending;
        };

        struct roman_part_t
        {
            u32string surface;
            u32string reading;
            u32string roman;
        };

        static constexpr char ROMAN_TABLE_FILE[] = "romanji-hiragana.tsv";
        static constexpr char KANA_TABLE_FILE[] = "kana-canonical.tsv";
        static constexpr char LOAD_TABLE_OPERATION[] = "japanese_composer_load_table";
        static constexpr char LOAD_RULE_OPERATION[] = "japanese_composer_load_rule";
        static constexpr char32_t TAB_CHARACTER = U'\t';
        static constexpr char32_t RETURN_CHARACTER = U'\r';
        static constexpr char32_t COMMENT_CHARACTER = U'#';
        static constexpr char32_t BOM_CHARACTER = U'\ufeff';
        static constexpr char32_t FIRST_UPPERCASE = U'A';
        static constexpr char32_t LAST_UPPERCASE = U'Z';
        static constexpr char32_t FIRST_LOWERCASE = U'a';
        static constexpr char32_t LAST_LOWERCASE = U'z';
        static constexpr char32_t CASE_OFFSET = U'a' - U'A';
        static constexpr char32_t FIRST_HIRAGANA = U'\u3041';
        static constexpr char32_t LAST_HIRAGANA = U'\u3096';
        static constexpr char32_t FIRST_HIRAGANA_ITERATION = U'\u309d';
        static constexpr char32_t LAST_HIRAGANA_ITERATION = U'\u309e';
        static constexpr char32_t FIRST_KATAKANA = U'\u30a1';
        static constexpr char32_t LAST_KATAKANA = U'\u30f6';
        static constexpr char32_t FIRST_KATAKANA_ITERATION = U'\u30fd';
        static constexpr char32_t LAST_KATAKANA_ITERATION = U'\u30fe';
        static constexpr char32_t SCRIPT_OFFSET = FIRST_KATAKANA - FIRST_HIRAGANA;
        static constexpr u32string_view NASAL_INPUT = U"n";
        static constexpr char32_t NASAL_CHARACTER = U'\u3093';
        static constexpr char32_t SEPARATOR_CHARACTER = U' ';
        static constexpr char32_t FIRST_HALF_KATAKANA = U'\uff61';
        static constexpr char32_t VOICED_MARK = U'\uff9e';
        static constexpr char32_t SEMIVOICED_MARK = U'\uff9f';
        static constexpr char32_t FIRST_ASCII_GRAPHIC = U'!';
        static constexpr char32_t LAST_ASCII_GRAPHIC = U'~';
        static constexpr char32_t FIRST_FULL_ASCII = U'\uff01';
        static constexpr char32_t LAST_FULL_ASCII = U'\uff5e';
        static constexpr char32_t ASCII_WIDTH_OFFSET = FIRST_FULL_ASCII - FIRST_ASCII_GRAPHIC;
        static constexpr char32_t FULL_WIDTH_SPACE = U'\u3000';
        static constexpr size_t KATAKANA_MAX_EXPANSION = 2u;
        static constexpr size_t ROMAN_CASE_COUNT = 3u;
        static constexpr size_t UPPERCASE_CONVERSION_INDEX = 1u;
        static constexpr size_t CAPITALIZED_CONVERSION_INDEX = 2u;
        static constexpr u32string_view HALF_KATAKANA_SOURCE = U"。「」、・ヲァィゥェォャュョッーアイウエオカキクケコサシスセソタチツテトナニヌネノハヒフヘホマミムメモヤユヨラリルレロワン゛゜";
        static constexpr u32string_view VOICED_SOURCE = U"ガギグゲゴザジズゼゾダヂヅデドバビブベボヴヷヺ";
        static constexpr u32string_view VOICED_BASE = U"カキクケコサシスセソタチツテトハヒフヘホウワヲ";
        static constexpr u32string_view SEMIVOICED_SOURCE = U"パピプペポ";
        static constexpr u32string_view SEMIVOICED_BASE = U"ハヒフヘホ";
        map<u32string, roman_rule_t, less<>> roman_rule_map;
        map<u32string, u32string, less<>> kana_code_map;
        size_t longest_kana_length = 0u;
        u32string completed;
        vector<shared_ptr<roman_part_t>> completed_part_list;
        u32string pending;
        size_t cursor = 0u;
        bool katakana_mode = false;
        japanese_character_form_t pending_form = japanese_character_form_t::hiragana;
        optional<japanese_character_form_t> last_form;
        size_t roman_case_index = 0u;
        bool pending_first_letter = true;

        static char32_t get_lowercase(char32_t character)
        {
            return ((character >= FIRST_UPPERCASE) && (character <= LAST_UPPERCASE)) ? static_cast<char32_t>(character + CASE_OFFSET) : character;
        }

        static u32string get_lowercase(const u32string &text)
        {
            u32string result = text;

            transform(result.begin(), result.end(), result.begin(), [](char32_t character)
            {
                return get_lowercase(character);
            });

            return result;
        }

        static bool get_uppercase(const u32string &text)
        {
            return any_of(text.begin(), text.end(), [](char32_t character)
            {
                return (character >= FIRST_UPPERCASE) && (character <= LAST_UPPERCASE);
            });
        }

        static char32_t get_script_character(char32_t character, bool katakana)
        {
            if(katakana && (((character >= FIRST_HIRAGANA) && (character <= LAST_HIRAGANA)) || ((character >= FIRST_HIRAGANA_ITERATION) && (character <= LAST_HIRAGANA_ITERATION))))
            {
                return static_cast<char32_t>(character + SCRIPT_OFFSET);
            }

            if(!katakana && (((character >= FIRST_KATAKANA) && (character <= LAST_KATAKANA)) || ((character >= FIRST_KATAKANA_ITERATION) && (character <= LAST_KATAKANA_ITERATION))))
            {
                return static_cast<char32_t>(character - SCRIPT_OFFSET);
            }

            return character;
        }

        static u32string normalize_reading(const u32string &text)
        {
            u32string result;

            for(char32_t character : text)
            {
                if((character == VOICED_MARK) || (character == SEMIVOICED_MARK))
                {
                    auto base = (character == VOICED_MARK) ? VOICED_BASE : SEMIVOICED_BASE;
                    auto source = (character == VOICED_MARK) ? VOICED_SOURCE : SEMIVOICED_SOURCE;
                    size_t index = result.empty() ? u32string_view::npos : base.find(get_script_character(result.back(), true));

                    if(index != u32string_view::npos)
                    {
                        result.back() = get_script_character(source[index], false);
                        continue;
                    }
                }

                if((character >= FIRST_HALF_KATAKANA) && ((character - FIRST_HALF_KATAKANA) < static_cast<char32_t>(HALF_KATAKANA_SOURCE.size())))
                {
                    character = HALF_KATAKANA_SOURCE[static_cast<size_t>(character - FIRST_HALF_KATAKANA)];
                }
                else if((character >= FIRST_FULL_ASCII) && (character <= LAST_FULL_ASCII))
                {
                    character = static_cast<char32_t>(character - ASCII_WIDTH_OFFSET);
                }

                result.push_back(get_script_character(character, false));
            }

            return result;
        }

        static u32string convert_reading(const u32string &text, japanese_character_form_t form)
        {
            u32string result;

            for(char32_t character : text)
            {
                if((form == japanese_character_form_t::full_alphanumeric) || (form == japanese_character_form_t::half_alphanumeric))
                {
                    if(form == japanese_character_form_t::full_alphanumeric)
                    {
                        if((character >= FIRST_ASCII_GRAPHIC) && (character <= LAST_ASCII_GRAPHIC))
                        {
                            character = static_cast<char32_t>(character + ASCII_WIDTH_OFFSET);
                        }
                        else if(character == SEPARATOR_CHARACTER)
                        {
                            character = FULL_WIDTH_SPACE;
                        }
                    }

                    result.push_back(character);
                    continue;
                }

                character = get_script_character(character, form != japanese_character_form_t::hiragana);

                if(form == japanese_character_form_t::half_katakana)
                {
                    size_t voiced = VOICED_SOURCE.find(character);
                    size_t semivoiced = SEMIVOICED_SOURCE.find(character);
                    char32_t mark = U'\0';

                    if(voiced != u32string_view::npos)
                    {
                        character = VOICED_BASE[voiced];
                        mark = VOICED_MARK;
                    }
                    else if(semivoiced != u32string_view::npos)
                    {
                        character = SEMIVOICED_BASE[semivoiced];
                        mark = SEMIVOICED_MARK;
                    }

                    size_t index = HALF_KATAKANA_SOURCE.find(character);

                    if(index != u32string_view::npos)
                    {
                        character = static_cast<char32_t>(FIRST_HALF_KATAKANA + static_cast<char32_t>(index));
                    }

                    result.push_back(character);

                    if(mark != U'\0')
                    {
                        result.push_back(mark);
                    }
                }
                else
                {
                    result.push_back(character);
                }
            }

            return result;
        }

        u32string get_fallback_roman(const u32string &reading) const
        {
            u32string result;
            size_t offset = 0u;

            while(offset < reading.size())
            {
                size_t length = min(longest_kana_length, reading.size() - offset);
                auto match = kana_code_map.end();

                while(length > 0u)
                {
                    match = kana_code_map.find(u32string_view(reading).substr(offset, length));

                    if(match != kana_code_map.end())
                    {
                        break;
                    }

                    length--;
                }

                if(match == kana_code_map.end())
                {
                    result.push_back(reading[offset]);
                    offset++;
                }
                else
                {
                    result += match->second;
                    offset += length;
                }
            }

            return result;
        }

        u32string convert_roman_case(u32string text, bool &first_letter) const
        {
            for(char32_t &character : text)
            {
                char32_t lowercase = get_lowercase(character);

                if((lowercase < FIRST_LOWERCASE) || (lowercase > LAST_LOWERCASE))
                {
                    continue;
                }

                if(roman_case_index == UPPERCASE_CONVERSION_INDEX)
                {
                    character = static_cast<char32_t>(lowercase - CASE_OFFSET);
                }
                else if(roman_case_index == CAPITALIZED_CONVERSION_INDEX)
                {
                    character = first_letter ? static_cast<char32_t>(lowercase - CASE_OFFSET) : lowercase;
                }

                first_letter = false;
            }

            return text;
        }

        u32string get_pending_display() const
        {
            bool first_letter = pending_first_letter;
            bool alphanumeric = (pending_form == japanese_character_form_t::full_alphanumeric) || (pending_form == japanese_character_form_t::half_alphanumeric);
            return convert_reading(alphanumeric ? convert_roman_case(pending, first_letter) : pending, pending_form);
        }

        static vector<u32string> read_table_row(string line)
        {
            u32string text = japanese_ime_support::convert_str_to_u32str(line);

            if(!text.empty() && (text.front() == BOM_CHARACTER))
            {
                text.erase(0u, 1u);
            }

            if(!text.empty() && (text.back() == RETURN_CHARACTER))
            {
                text.pop_back();
            }

            if(text.empty() || (text.front() == COMMENT_CHARACTER))
            {
                return {};
            }

            vector<u32string> field_list;
            size_t start = 0u;

            while(true)
            {
                size_t end = text.find(TAB_CHARACTER, start);
                field_list.push_back(text.substr(start, (end == u32string::npos) ? end : (end - start)));

                if(end == u32string::npos)
                {
                    break;
                }

                start = end + 1u;
            }

            JAPANESE_IME_REQUIRE((field_list.size() >= 2u) && !field_list.front().empty(), easyvrui::error_key_t::operation_failed, LOAD_RULE_OPERATION);
            return field_list;
        }

        void load_table(const filesystem::path &path, bool roman)
        {
            ifstream stream(path, ios::binary);
            JAPANESE_IME_REQUIRE(stream.is_open(), easyvrui::error_key_t::operation_failed, LOAD_TABLE_OPERATION);
            string line;

            while(getline(stream, line))
            {
                auto field_list = read_table_row(move(line));

                if(field_list.empty())
                {
                    continue;
                }

                if(roman)
                {
                    u32string remainder = (field_list.size() > 2u) ? field_list[2u] : u32string{};
                    JAPANESE_IME_REQUIRE(!field_list[1u].empty() || !remainder.empty(), easyvrui::error_key_t::operation_failed, LOAD_RULE_OPERATION);
                    roman_rule_map.insert_or_assign(field_list[0u], roman_rule_t{move(field_list[1u]), move(remainder)});
                }
                else
                {
                    JAPANESE_IME_REQUIRE(!field_list[1u].empty(), easyvrui::error_key_t::operation_failed, LOAD_RULE_OPERATION);
                    longest_kana_length = max(longest_kana_length, field_list[0u].size());
                    kana_code_map.insert_or_assign(move(field_list[0u]), move(field_list[1u]));
                }
            }

            JAPANESE_IME_REQUIRE(stream.eof() && !stream.bad(), easyvrui::error_key_t::operation_failed, LOAD_TABLE_OPERATION);
        }

        void append_completed(const u32string &text, const u32string &roman)
        {
            auto part = make_shared<roman_part_t>(roman_part_t{text, normalize_reading(text), roman});
            completed.insert(cursor, text);
            completed_part_list.insert(completed_part_list.begin() + static_cast<ptrdiff_t>(cursor), text.size(), part);
            cursor += text.size();
        }

        void process_pending()
        {
            while(!pending.empty())
            {
                u32string input = get_lowercase(pending);
                auto prefix = roman_rule_map.lower_bound(input);

                if((prefix != roman_rule_map.end()) && u32string_view(prefix->first).starts_with(input))
                {
                    auto descendant = prefix;

                    if(descendant->first == input)
                    {
                        descendant++;
                    }

                    if((prefix->first != input) || ((descendant != roman_rule_map.end()) && u32string_view(descendant->first).starts_with(input)))
                    {
                        return;
                    }
                }

                size_t match_length = input.size();
                auto match = roman_rule_map.end();

                while(match_length > 0u)
                {
                    match = roman_rule_map.find(u32string_view(input).substr(0u, match_length));

                    if(match != roman_rule_map.end())
                    {
                        break;
                    }

                    match_length--;
                }

                if(match == roman_rule_map.end())
                {
                    append_completed(pending.substr(0u, 1u), pending.substr(0u, 1u));
                    pending.erase(0u, 1u);
                    continue;
                }

                size_t raw_length = match_length;
                u32string raw = pending.substr(0u, raw_length);
                u32string remainder = match->second.pending;

                if((remainder.size() <= raw.size()) && (get_lowercase(raw.substr(raw.size() - remainder.size())) == remainder))
                {
                    remainder = raw.substr(raw.size() - remainder.size());
                }
                else if(get_uppercase(raw))
                {
                    for(char32_t &character : remainder)
                    {
                        if((character >= FIRST_LOWERCASE) && (character <= LAST_LOWERCASE))
                        {
                            character = static_cast<char32_t>(character - CASE_OFFSET);
                        }
                    }
                }

                remainder += pending.substr(raw_length);

                if(remainder.size() >= pending.size())
                {
                    return;
                }

                u32string output = match->second.output;

                if(get_uppercase(raw) || katakana_mode)
                {
                    for(char32_t &character : output)
                    {
                        character = get_script_character(character, true);
                    }
                }

                size_t carried_length = match->second.pending.size();
                size_t consumed_length = (carried_length < raw.size()) ? (raw.size() - carried_length) : raw.size();
                append_completed(output, raw.substr(0u, consumed_length));
                pending = move(remainder);
            }
        }

    public:
        explicit implementation(const filesystem::path &resource_directory)
        {
            load_table(resource_directory / ROMAN_TABLE_FILE, true);
            load_table(resource_directory / KANA_TABLE_FILE, false);
            JAPANESE_IME_REQUIRE(!roman_rule_map.empty() && !kana_code_map.empty(), easyvrui::error_key_t::operation_failed, LOAD_TABLE_OPERATION);
        }

        u32string get_display() const
        {
            u32string result = completed;
            result.insert(cursor, get_pending_display());
            return result;
        }

        size_t get_determined_length() const
        {
            return pending.empty() ? completed.size() : cursor;
        }

        u32string get_reading() const
        {
            return normalize_reading(completed.substr(0u, get_determined_length()));
        }

        size_t get_cursor() const
        {
            return cursor + pending.size();
        }

        bool has_text() const
        {
            return !completed.empty() || !pending.empty();
        }

        void insert_text(const u32string &text)
        {
            last_form.reset();
            pending_form = japanese_character_form_t::hiragana;

            for(char32_t character : text)
            {
                pending.push_back(character);
                process_pending();
            }
        }

        bool erase_previous_character()
        {
            last_form.reset();

            if(!pending.empty())
            {
                pending.pop_back();
                return true;
            }

            if(cursor == 0u)
            {
                return false;
            }

            cursor--;
            completed.erase(cursor, 1u);
            completed_part_list.erase(completed_part_list.begin() + static_cast<ptrdiff_t>(cursor));
            return true;
        }

        bool erase_next_character()
        {
            last_form.reset();

            if(cursor >= completed.size())
            {
                return false;
            }

            completed.erase(cursor, 1u);
            completed_part_list.erase(completed_part_list.begin() + static_cast<ptrdiff_t>(cursor));
            return true;
        }

        void finish_pending(bool resolve_n)
        {
            if(resolve_n && (get_lowercase(pending) == NASAL_INPUT))
            {
                append_completed(u32string(1u, get_script_character(NASAL_CHARACTER, get_uppercase(pending) || katakana_mode)), pending);
            }
            else
            {
                append_completed(get_pending_display(), pending);
            }

            pending.clear();
            pending_form = japanese_character_form_t::hiragana;
        }

        void set_cursor(size_t position)
        {
            last_form.reset();
            finish_pending(false);
            cursor = min(position, completed.size());
        }

        void move_cursor(int32_t offset)
        {
            last_form.reset();
            finish_pending(false);

            if(offset < 0)
            {
                size_t distance = static_cast<size_t>(-static_cast<int64_t>(offset));
                cursor -= min(cursor, distance);
            }
            else
            {
                cursor += min(completed.size() - cursor, static_cast<size_t>(offset));
            }
        }

        void remove_prefix(size_t length)
        {
            last_form.reset();
            size_t removed = min(length, completed.size());
            completed.erase(0u, removed);
            completed_part_list.erase(completed_part_list.begin(), completed_part_list.begin() + static_cast<ptrdiff_t>(removed));
            cursor -= min(cursor, removed);
        }

        void set_katakana_mode(bool enabled)
        {
            katakana_mode = enabled;
        }

        void convert_character_form(japanese_character_form_t form)
        {
            bool alphanumeric = (form == japanese_character_form_t::full_alphanumeric) || (form == japanese_character_form_t::half_alphanumeric);
            roman_case_index = (alphanumeric && (last_form == form)) ? ((roman_case_index + 1u) % ROMAN_CASE_COUNT) : 0u;
            last_form = form;
            bool first_letter = true;
            u32string result;
            vector<shared_ptr<roman_part_t>> part_list;
            size_t offset = 0u;
            size_t next_cursor = 0u;

            while(offset < completed.size())
            {
                auto part = completed_part_list[offset];
                size_t end = offset + 1u;

                while((end < completed.size()) && (completed_part_list[end] == part))
                {
                    end++;
                }

                auto surface = completed.substr(offset, end - offset);
                bool intact = surface == part->surface;
                auto reading = intact ? part->reading : normalize_reading(surface);
                auto roman = intact ? part->roman : get_fallback_roman(reading);
                auto converted = convert_reading(alphanumeric ? convert_roman_case(roman, first_letter) : reading, form);
                auto next = make_shared<roman_part_t>(roman_part_t{converted, move(reading), move(roman)});
                part_list.insert(part_list.end(), converted.size(), next);

                if(cursor >= end)
                {
                    next_cursor = result.size() + converted.size();
                }
                else if(cursor > offset)
                {
                    next_cursor = result.size() + min(cursor - offset, converted.size());
                }

                result += converted;
                offset = end;
            }

            completed = move(result);
            completed_part_list = move(part_list);
            cursor = next_cursor;
            pending_form = form;
            pending_first_letter = first_letter;
        }

        void convert_script(bool katakana)
        {
            convert_character_form(katakana ? japanese_character_form_t::full_katakana : japanese_character_form_t::hiragana);
        }

        optional<japanese_query_t> get_query() const
        {
            if(!pending.empty() || completed.empty())
            {
                return nullopt;
            }

            japanese_query_t result;
            size_t offset = 0u;

            while(offset < completed.size())
            {
                size_t length = min(longest_kana_length * KATAKANA_MAX_EXPANSION, completed.size() - offset);
                auto match = kana_code_map.end();

                while(length > 0u)
                {
                    auto reading = normalize_reading(completed.substr(offset, length));
                    match = kana_code_map.find(reading);

                    if(match != kana_code_map.end())
                    {
                        break;
                    }

                    length--;
                }

                if(match == kana_code_map.end())
                {
                    return nullopt;
                }

                if(!result.text.empty())
                {
                    result.text.push_back(SEPARATOR_CHARACTER);
                }

                result.text += match->second;
                offset += length;
                result.part_list.push_back(japanese_query_part_t{offset, result.text.size()});
            }

            return result;
        }

        void clear()
        {
            completed.clear();
            completed_part_list.clear();
            pending.clear();
            pending_form = japanese_character_form_t::hiragana;
            last_form.reset();
            roman_case_index = 0u;
            pending_first_letter = true;
            cursor = 0u;
        }
};

japanese_composer::japanese_composer(const filesystem::path &resource_directory) : state(make_unique<implementation>(resource_directory))
{
}

japanese_composer::~japanese_composer() = default;

u32string japanese_composer::get_display() const
{
    return state->get_display();
}

size_t japanese_composer::get_determined_length() const
{
    return state->get_determined_length();
}

u32string japanese_composer::get_reading() const
{
    return state->get_reading();
}

size_t japanese_composer::get_cursor() const
{
    return state->get_cursor();
}

bool japanese_composer::has_text() const
{
    return state->has_text();
}

void japanese_composer::insert_text(const u32string &text)
{
    state->insert_text(text);
}

bool japanese_composer::erase_previous_character()
{
    return state->erase_previous_character();
}

bool japanese_composer::erase_next_character()
{
    return state->erase_next_character();
}

void japanese_composer::set_cursor(size_t position)
{
    state->set_cursor(position);
}

void japanese_composer::move_cursor(int32_t offset)
{
    state->move_cursor(offset);
}

void japanese_composer::finish_pending(bool resolve_n)
{
    state->finish_pending(resolve_n);
}

void japanese_composer::remove_prefix(size_t length)
{
    state->remove_prefix(length);
}

void japanese_composer::convert_script(bool katakana)
{
    state->convert_script(katakana);
}

void japanese_composer::convert_character_form(japanese_character_form_t form)
{
    state->convert_character_form(form);
}

void japanese_composer::set_katakana_mode(bool enabled)
{
    state->set_katakana_mode(enabled);
}

optional<japanese_query_t> japanese_composer::get_query() const
{
    return state->get_query();
}

void japanese_composer::clear()
{
    state->clear();
}