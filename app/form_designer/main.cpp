#include "designer_window.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

using namespace std;

int32_t wmain(int32_t argument_count, wchar_t *argument_list[])
{
    try
    {
        easyvrui::set_application_name(U"form_designer");
        auto designer = make_shared<designer_window>(U"form_designer");

        for(int32_t index = 1;index < argument_count;index++)
        {
            wstring_view argument(argument_list[index]);

            if(argument.starts_with(L"--easyvrui-"))
            {
                continue;
            }

            filesystem::path path(argument);
            wstring extension = path.extension().wstring();

            ranges::transform(extension, extension.begin(), [](wchar_t character)
            {
                return ((character >= L'A') && (character <= L'Z')) ? static_cast<wchar_t>(character + (L'a' - L'A')) : character;
            });

            if(extension == L".easyvruifrm")
            {
                designer->open_document(path);
            }
        }

        designer->show();
        easyvrui::run(U"form_designer");
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvrui::get_error_message(error)) << '\n';
        return 1;
    }
}