#include "ipc_security.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <bcrypt.h>
#include <security.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

using namespace std;

constexpr NTSTATUS CRYPTOGRAPHY_SUCCESS_STATUS = 0;

void require_security_status_condition(int32_t status, string_view expression, const source_location &location)
{
    if(status != static_cast<int32_t>(SEC_E_OK))
    {
        fail(error_key_t::tls_operation_failed, vector<string>{to_string(status), string(expression)}, location, (string(expression) + " == SEC_E_OK"));
    }
}

static constexpr size_t SHA256_BLOCK_BYTE_COUNT = 64u;
#ifdef EASYVRUI_CRYPTOGRAPHY_TEST_CHUNK_BYTE_COUNT
static constexpr size_t CRYPTOGRAPHY_CHUNK_BYTE_COUNT = EASYVRUI_CRYPTOGRAPHY_TEST_CHUNK_BYTE_COUNT;

#else

static constexpr size_t CRYPTOGRAPHY_CHUNK_BYTE_COUNT = static_cast<size_t>(numeric_limits<ULONG>::max());

#endif

static_assert((CRYPTOGRAPHY_CHUNK_BYTE_COUNT > 0u) && (CRYPTOGRAPHY_CHUNK_BYTE_COUNT <= static_cast<size_t>(numeric_limits<ULONG>::max())));

static ULONG get_cryptography_chunk_byte_count(size_t remaining)
{
    return static_cast<ULONG>(min(remaining, CRYPTOGRAPHY_CHUNK_BYTE_COUNT));
}

static vector<uint8_t> calculate_sha256_byte_buffer(string_view key, string_view message, ULONG flag)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    REQUIRE(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, flag) == CRYPTOGRAPHY_SUCCESS_STATUS, error_key_t::authentication_failed);

    auto close_algorithm = [](BCRYPT_ALG_HANDLE value)
    {
        BCryptCloseAlgorithmProvider(value, 0u);
    };

    unique_ptr<void, decltype(close_algorithm)> algorithm_owner(algorithm, close_algorithm);
    DWORD object_size = 0u;
    DWORD hash_size = 0u;
    DWORD received = 0u;
    REQUIRE(BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&object_size), static_cast<ULONG>(sizeof(object_size)), &received, 0u) == CRYPTOGRAPHY_SUCCESS_STATUS, error_key_t::authentication_failed);
    REQUIRE(BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hash_size), static_cast<ULONG>(sizeof(hash_size)), &received, 0u) == CRYPTOGRAPHY_SUCCESS_STATUS, error_key_t::authentication_failed);
    vector<uint8_t> object(static_cast<size_t>(object_size));
    vector<uint8_t> hash(static_cast<size_t>(hash_size));
    BCRYPT_HASH_HANDLE handle = nullptr;
    NTSTATUS status = BCryptCreateHash(algorithm, &handle, object.data(), object_size, reinterpret_cast<PUCHAR>(const_cast<char *>(key.data())), static_cast<ULONG>(key.size()), 0u);

    auto destroy_hash = [](BCRYPT_HASH_HANDLE value)
    {
        BCryptDestroyHash(value);
    };

    unique_ptr<void, decltype(destroy_hash)> hash_owner(handle, destroy_hash);
    REQUIRE(status == CRYPTOGRAPHY_SUCCESS_STATUS, error_key_t::authentication_failed);
    size_t offset = 0u;

    while(offset < message.size())
    {
        ULONG chunk_byte_count = get_cryptography_chunk_byte_count(message.size() - offset);
        REQUIRE(BCryptHashData(handle, reinterpret_cast<PUCHAR>(const_cast<char *>(message.data() + offset)), chunk_byte_count, 0u) == CRYPTOGRAPHY_SUCCESS_STATUS, error_key_t::authentication_failed);
        offset += static_cast<size_t>(chunk_byte_count);
    }

    REQUIRE(BCryptFinishHash(handle, hash.data(), hash_size, 0u) == CRYPTOGRAPHY_SUCCESS_STATUS, error_key_t::authentication_failed);
    return hash;
}

string generate_random_hex(size_t byte_count)
{
    vector<uint8_t> value(byte_count);
    size_t offset = 0u;

    while(offset < value.size())
    {
        ULONG chunk_byte_count = get_cryptography_chunk_byte_count(value.size() - offset);
        REQUIRE(BCryptGenRandom(nullptr, value.data() + offset, chunk_byte_count, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == CRYPTOGRAPHY_SUCCESS_STATUS, error_key_t::service_credential_failed);
        offset += static_cast<size_t>(chunk_byte_count);
    }

    return convert_byte_buffer_to_hex(value.data(), value.size());
}

string calculate_hmac_sha256_hex(string_view key, string_view message)
{
    vector<uint8_t> normalized_key;

    if(key.size() > SHA256_BLOCK_BYTE_COUNT)
    {
        normalized_key = calculate_sha256_byte_buffer({}, key, 0u);
        key = string_view(reinterpret_cast<const char *>(normalized_key.data()), normalized_key.size());
    }

    auto hash = calculate_sha256_byte_buffer(key, message, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    return convert_byte_buffer_to_hex(hash.data(), hash.size());
}