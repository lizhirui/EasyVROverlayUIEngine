#include "application_environment.h"
#include "application_support.h"
#include <easyvrui.h>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace std;

filesystem::path get_user_directory()
{
    static constexpr wchar_t USER_PROFILE_VARIABLE[] = L"USERPROFILE";
    size_t count = 0u;
    JAPANESE_IME_REQUIRE((_wgetenv_s(&count, nullptr, 0u, USER_PROFILE_VARIABLE) == 0) && (count > 1u), easyvrui::error_key_t::operation_failed, "get_user_directory");
    vector<wchar_t> directory_buffer(count);
    JAPANESE_IME_REQUIRE((_wgetenv_s(&count, directory_buffer.data(), directory_buffer.size(), USER_PROFILE_VARIABLE) == 0) && (count > 1u), easyvrui::error_key_t::operation_failed, "get_user_directory");
    filesystem::path result(directory_buffer.data());
    JAPANESE_IME_REQUIRE(result.is_absolute(), easyvrui::error_key_t::operation_failed, "get_user_directory");
    return result;
}

filesystem::path get_user_data_directory(const u32string &application_name)
{
    filesystem::path name(application_name);
    JAPANESE_IME_REQUIRE((!name.empty() && !name.has_root_path()) && ((!name.has_parent_path() && (name != ".")) && (name != "..")), easyvrui::error_key_t::name_invalid, "get_user_data_directory");
    return (get_user_directory() / "easyvrui") / name;
}

filesystem::path get_resource_directory(const u32string &resource_name)
{
    filesystem::path name(resource_name);
    JAPANESE_IME_REQUIRE(!name.empty() && !name.has_root_path(), easyvrui::error_key_t::name_invalid, "get_resource_directory");

    for(const auto &component : name)
    {
        JAPANESE_IME_REQUIRE(component != "..", easyvrui::error_key_t::name_invalid, "get_resource_directory");
    }

    return easyvrui::get_application_directory() / name;
}