#include "python_blank_trampoline.h"
#include "easyvrui/control/blank.h"
#include <string>

python_blank_trampoline::python_blank_trampoline(const std::u32string &name) : easyvrui::blank(name)
{
}