#include "panel.h"
#include <string>

namespace easyvrui
{
    using namespace std;

    panel::panel(const u32string &name) : panel(name, U"panel")
    {
    }

    panel::panel(const u32string &name, const u32string &type) : container_control(name, type)
    {
        set_background_color(0u);
    }
}