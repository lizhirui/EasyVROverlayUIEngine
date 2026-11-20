#include "error.h"
#include "language_pack.h"
#include "common/text_encoding.h"
#include <magic_enum/magic_enum.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

template <>
struct magic_enum::customize::enum_range<easyvrui::language_key_t>
{
    static constexpr int32_t min = 0;
    static constexpr int32_t max = static_cast<int32_t>(easyvrui::language_key_t::native_service_start_failed);
};

static_assert(magic_enum::enum_count<easyvrui::language_key_t>() == (static_cast<size_t>(easyvrui::language_key_t::native_service_start_failed) + size_t{1u}));

namespace easyvrui
{
    using namespace std;

    string_view get_language_key(language_key_t key)
    {
        auto name = magic_enum::enum_name(key);
        return name.empty() ? magic_enum::enum_name(language_key_t::unknown) : name;
    }

    string get_localized_error(language_key_t key, const vector<string> &argument_list)
    {
        return language_pack::get_current().get_message(string(get_language_key(key)), argument_list);
    }

    void select_error_language(const string &language)
    {
        language_pack::get_current().select_language(convert_str_to_u32str(language));
    }

    string get_error_language()
    {
        return language_pack::get_current().get_code();
    }
}