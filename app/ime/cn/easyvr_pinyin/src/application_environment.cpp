#include "application_environment.h"
#include "driver/process/application_environment.h"
#include "easyvr/common/error.h"
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace std;
using easyvr::require_condition;

filesystem::path get_user_directory()
{
    static constexpr wchar_t USER_PROFILE_VARIABLE[] = L"USERPROFILE";
    size_t count = 0u;
    REQUIRE((_wgetenv_s(&count, nullptr, 0u, USER_PROFILE_VARIABLE) == 0) && (count > 1u), easyvr::error_key_t::operation_failed, "get_user_directory");
    vector<wchar_t> directory_buffer(count);
    REQUIRE((_wgetenv_s(&count, directory_buffer.data(), directory_buffer.size(), USER_PROFILE_VARIABLE) == 0) && (count > 1u), easyvr::error_key_t::operation_failed, "get_user_directory");
    filesystem::path result(directory_buffer.data());
    REQUIRE(result.is_absolute(), easyvr::error_key_t::operation_failed, "get_user_directory");
    return result;
}

filesystem::path get_user_data_directory(const u32string &application_name)
{
    filesystem::path name(application_name);
    REQUIRE((!name.empty() && !name.has_root_path()) && ((!name.has_parent_path() && (name != ".")) && (name != "..")), easyvr::error_key_t::name_invalid, "get_user_data_directory");
    return (get_user_directory() / "easyvr") / name;
}

filesystem::path get_resource_directory(const u32string &resource_name)
{
    filesystem::path name(resource_name);
    REQUIRE(!name.empty() && !name.has_root_path(), easyvr::error_key_t::name_invalid, "get_resource_directory");

    for(const auto &component : name)
    {
        REQUIRE(component != "..", easyvr::error_key_t::name_invalid, "get_resource_directory");
    }

    return easyvr::get_application_directory() / name;
}