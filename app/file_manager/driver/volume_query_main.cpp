#include "volume_query.h"
#include <exception>
#include <filesystem>
#include <string_view>
#include <utility>

using namespace std;

bool is_install_path_separate(const filesystem::path &source_path, const filesystem::path &target_path)
{
    auto source = filesystem::canonical(source_path);
    auto target = filesystem::weakly_canonical(target_path);

    auto check_overlap = [](filesystem::path child, const filesystem::path &parent)
    {
        while(!child.empty())
        {
            if(filesystem::exists(child) && filesystem::equivalent(child, parent))
            {
                return true;
            }

            auto next = child.parent_path();

            if(next == child)
            {
                break;
            }

            child = move(next);
        }

        return false;
    };

    return !check_overlap(target, source) && (!filesystem::exists(target) || !check_overlap(source, target));
}

int wmain(int argc, wchar_t **argv)
{
    try
    {
        if((argc == 4) && (wstring_view(argv[1]) == L"--check-install-separation"))
        {
            return is_install_path_separate(argv[2], argv[3]) ? 0 : 1;
        }

        return ((argc == 2) && (wstring_view(argv[1]) == L"--worker")) ? volume_query::run_worker() : 1;
    }
    catch(const exception &)
    {
        return 1;
    }
}