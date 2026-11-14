#include "designer_window.h"
#include "easyvr/application.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/text_encoding.h"
#include "driver/process/application_environment.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

using namespace std;

int32_t main()
{
    try
    {
        easyvr::set_session_name(U"form_designer");
        auto designer = make_shared<designer_window>(U"form_designer");
        auto argument_list = easyvr::get_command_argument_list();

        for(size_t index = 0u;index < argument_list.size();index++)
        {
            filesystem::path path(argument_list[index]);
            wstring extension = path.extension().wstring();

            ranges::transform(extension, extension.begin(), [](wchar_t character)
            {
                return ((character >= L'A') && (character <= L'Z')) ? static_cast<wchar_t>(character + (L'a' - L'A')) : character;
            });

            if(extension == L".easyvrui")
            {
                designer->open_document(path);
            }
        }

        designer->show();
        easyvr::run(U"form_designer");
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}