#include "screen_application.h"
#include "driver/messagebox.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>

int32_t main()
{
    try
    {
        easyvrui::set_application_name(U"easyvrscreen");
        screen_application application;
        application.run();
        return 0;
    }
    catch(const std::exception &error)
    {
        show_native_messagebox(easyvrui::get_error_message(error));
        return 1;
    }
}