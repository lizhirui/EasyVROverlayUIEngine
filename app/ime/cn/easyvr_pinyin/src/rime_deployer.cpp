#include "rime_engine.h"
#include "easyvr/common/error.h"
#include "easyvr/common/error_diagnostic.h"
#include "easyvr/common/text_encoding.h"
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

using namespace std;
using easyvr::require_condition;

int wmain(int argc, wchar_t *argv[])
{
    try
    {
        REQUIRE(argc == 4, easyvr::error_key_t::operation_failed, "rime_deployer resource_directory build_user_directory schema_id");
        filesystem::path resource_directory = filesystem::absolute(argv[1]);
        filesystem::path user_directory = filesystem::absolute(argv[2]);
        REQUIRE(resource_directory != user_directory, easyvr::error_key_t::operation_failed, "rime_deployer_separate_user_directory");
        auto start = chrono::steady_clock::now();
        string schema_id = easyvr::convert_u32str_to_str(filesystem::path(argv[3]).u32string());
        {
            rime_engine engine(resource_directory, user_directory, schema_id);
        }

        auto built_directory = user_directory / "build";
        REQUIRE(filesystem::is_regular_file(built_directory / (schema_id + ".schema.yaml")), easyvr::error_key_t::operation_failed, "rime_deployer_compiled_schema");
        auto cache_directory = resource_directory / "build";
        filesystem::create_directories(cache_directory);
        filesystem::copy(built_directory, cache_directory, filesystem::copy_options::recursive | filesystem::copy_options::overwrite_existing);
        auto elapsed = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - start).count();
        ((((cout << "Prebuilt Rime schema ") << schema_id) << "; elapsed_ms=") << elapsed) << '\n';
        return 0;
    }
    catch(const exception &error)
    {
        (cerr << easyvr::get_error_message(error)) << '\n';
        return 1;
    }
}