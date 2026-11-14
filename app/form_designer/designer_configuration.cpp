#include "designer_configuration.h"
#include "driver/design_file.h"
#include "driver/process/application_environment.h"
#include "easyvr/common/text_encoding.h"
#include <json.hpp>
#include <exception>
#include <filesystem>
#include <string>
#include <system_error>

using namespace std;

filesystem::path designer_configuration::get_default_path()
{
    auto directory = easyvr::get_environment_variable(USER_PROFILE_ENVIRONMENT);

    if(directory.empty())
    {
        directory = easyvr::get_environment_variable(HOME_ENVIRONMENT);
    }

    filesystem::path root(directory);
    return root.is_absolute() ? (((root / CONFIG_ROOT_DIRECTORY) / CONFIG_APP_DIRECTORY) / CONFIG_FILE_NAME) : filesystem::path{};
}

void designer_configuration::load_configuration()
{
    if(config_path.empty())
    {
        return;
    }

    try
    {
        error_code error;

        if(!filesystem::is_regular_file(config_path, error) || error)
        {
            return;
        }

        auto value = nlohmann::json::parse(design_file::read_text(config_path));

        if(!value.is_object() || !value.contains(CONFIG_KEY_LAST_DIRECTORY))
        {
            return;
        }

        const auto &directory = value.at(CONFIG_KEY_LAST_DIRECTORY);

        if(!directory.is_string())
        {
            return;
        }

        filesystem::path candidate(easyvr::convert_str_to_u32str(directory.get<string>()));

        if((candidate.is_absolute() && filesystem::is_directory(candidate, error)) && !error)
        {
            last_directory = candidate.lexically_normal();
        }
    }
    catch(const exception &)
    {
    }
}

designer_configuration::designer_configuration(const filesystem::path &path) : config_path(path.empty() ? get_default_path() : filesystem::absolute(path))
{
    load_configuration();
}

const filesystem::path &designer_configuration::get_last_directory() const
{
    return last_directory;
}

bool designer_configuration::set_last_directory(const filesystem::path &path)
{
    try
    {
        error_code error;
        auto directory = filesystem::absolute(path, error).lexically_normal();

        if((error || !filesystem::is_directory(directory, error)) || error)
        {
            return false;
        }

        last_directory = directory;

        if(config_path.empty())
        {
            return false;
        }

        filesystem::create_directories(config_path.parent_path());
        nlohmann::json value{{CONFIG_KEY_LAST_DIRECTORY, easyvr::convert_u32str_to_str(directory.u32string())}};
        return design_file::write_text(config_path, value.dump(4));
    }
    catch(const exception &)
    {
        return false;
    }
}