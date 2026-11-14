#include "designer_error.h"
#include "designer_language.h"
#include "easyvr/common/text_encoding.h"
#include <source_location>
#include <string>
#include <string_view>

using namespace std;

string designer_error::get_detail(const u32string &key)
{
    static const designer_language LANGUAGE;
    return easyvr::convert_u32str_to_str(LANGUAGE.get_text(key));
}

designer_error::designer_error(const u32string &key, string_view condition, const source_location &location) : runtime_error(easyvr::error_diagnostic(location, condition).get_message(easyvr::convert_u32str_to_str(key), get_detail(key))), easyvr::error_diagnostic(location, condition), KEY(key)
{
}

const u32string &designer_error::get_key() const
{
    return KEY;
}