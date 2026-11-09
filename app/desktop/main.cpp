#include "desktop_window.h"
#include "easyvr/application.h"
#include "easyvr/common/error_diagnostic.h"
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>

using namespace std;

int32_t main()
{
    try
    {
        auto desktop = make_shared<desktop_window>(U"desktop");
        desktop->show();
        desktop->hide();
        easyvr::run();
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}