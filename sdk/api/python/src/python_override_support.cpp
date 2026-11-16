#include "python_override_support.h"

python_override_support::override_scope::~override_scope() = default;

const pybind11::function &python_override_support::override_scope::get_callback() const
{
    return callback;
}