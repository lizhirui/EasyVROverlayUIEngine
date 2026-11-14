#include "demo_scene.h"
#include "easyvr/application.h"
#include "easyvr/common/error_diagnostic.h"
#include <cstdint>
#include <exception>
#include <iostream>

using namespace std;

int32_t main()
{
    try
    {
        easyvr::set_session_name(U"demo_cpp");
        demo_scene demo;
        demo.set_up_scene();
        easyvr::run(U"demo_cpp");
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}