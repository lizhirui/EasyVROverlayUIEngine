#include "demo_scene.h"
#include <easyvrui.h>
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t main()
{
    try
    {
        easyvrui::set_application_name(U"demo_cpp");
        demo_scene demo;
        demo.set_up_scene();
        easyvrui::run(U"demo_cpp");
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}