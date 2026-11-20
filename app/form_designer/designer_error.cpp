#include "designer_error.h"
#include "application_support.h"
#include "designer_language.h"
#include <easyvrui.h>
#include <cmath>
#include <cstdint>
#include <limits>
#include <source_location>
#include <string>
#include <string_view>

using namespace std;

string designer_error::get_detail(const u32string &key)
{
    static const designer_language LANGUAGE;
    return form_designer_support::convert_u32str_to_str(LANGUAGE.get_text(key));
}

designer_error::designer_error(const u32string &key, string_view condition, const source_location &location) : runtime_error(easyvrui::error_diagnostic(location, condition).get_message(form_designer_support::convert_u32str_to_str(key), get_detail(key))), easyvrui::error_diagnostic(location, condition), KEY(key)
{
}

const u32string &designer_error::get_key() const
{
    return KEY;
}

uint64_t convert_to_design_coordinate(double value)
{
    if(!isfinite(value))
    {
        throw easyvrui::engine_error(easyvrui::error_key_t::finite_number_required, {"coordinate"}, source_location::current(), "isfinite(value)");
    }

    if(value <= 0.0)
    {
        return 0u;
    }

    if(value >= static_cast<double>(numeric_limits<uint64_t>::max()))
    {
        return numeric_limits<uint64_t>::max();
    }

    return static_cast<uint64_t>(value);
}

void validate_design_name(const u32string &name)
{
    if(name.empty() || (name.find(U'\0') != u32string::npos))
    {
        throw easyvrui::engine_error(easyvrui::error_key_t::name_invalid, {}, source_location::current(), "!name.empty() && (name.find(U'\\0') == u32string::npos)");
    }
}