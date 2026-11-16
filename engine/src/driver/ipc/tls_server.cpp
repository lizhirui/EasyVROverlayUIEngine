#include "tls_server.h"
#include "tls_connection.h"
#include "tls_server_credential.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <bcrypt.h>
#include <ncrypt.h>
#include <wincrypt.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;

class tls_server::implementation
{
    private:
        static constexpr NTSTATUS CRYPTOGRAPHY_SUCCESS_STATUS = 0;
        static constexpr NCRYPT_HANDLE INVALID_KEY_HANDLE = 0u;
        static constexpr WORD CERTIFICATE_EXPIRATION_YEAR = 9999u;
        static constexpr WORD CERTIFICATE_EXPIRATION_MONTH = 12u;
        static constexpr WORD CERTIFICATE_EXPIRATION_DAY = 31u;
        static constexpr WORD CERTIFICATE_EXPIRATION_HOUR = 23u;
        static constexpr WORD CERTIFICATE_EXPIRATION_MINUTE = 59u;
        static constexpr WORD CERTIFICATE_EXPIRATION_SECOND = 59u;
        static constexpr DWORD CERTIFICATE_KEY_BIT_COUNT = 256u;
        static constexpr DWORD CNG_LEGACY_KEY_SPEC = 0u;
        static constexpr DWORD CNG_PROVIDER_TYPE = 0u;
        static constexpr size_t VERIFICATION_DIGEST_SIZE = 32u;
        static constexpr wchar_t CERTIFICATE_KEY_NAME[] = L"EasyVROverlayUIEngine.TlsCertificate";
        static constexpr wchar_t CERTIFICATE_SUBJECT[] = L"CN=EasyVRUI Overlay UI Engine";
        static constexpr wchar_t CERTIFICATE_SUBJECT_SEARCH[] = L"EasyVRUI Overlay UI Engine";
        HCERTSTORE store = nullptr;
        NCRYPT_PROV_HANDLE provider = INVALID_KEY_HANDLE;
        NCRYPT_KEY_HANDLE key = INVALID_KEY_HANDLE;
        PCCERT_CONTEXT certificate = nullptr;
        shared_ptr<tls_server_credential> tls_credential;
        string access_credential;
        string public_key_fingerprint_value;

        bool does_private_key_match_algorithm() const
        {
            array<wchar_t, sizeof(NCRYPT_ECDSA_P256_ALGORITHM) / sizeof(wchar_t)> algorithm{};
            DWORD received = 0u;
            SECURITY_STATUS status = NCryptGetProperty(key, NCRYPT_ALGORITHM_PROPERTY, reinterpret_cast<PBYTE>(algorithm.data()), static_cast<DWORD>(sizeof(algorithm)), &received, 0u);

            if(((status != ERROR_SUCCESS) || (received != static_cast<DWORD>(sizeof(algorithm)))) || (wstring(algorithm.data(), algorithm.size()) != wstring(NCRYPT_ECDSA_P256_ALGORITHM, algorithm.size())))
            {
                return false;
            }

            DWORD bit_count = 0u;
            status = NCryptGetProperty(key, NCRYPT_LENGTH_PROPERTY, reinterpret_cast<PBYTE>(&bit_count), static_cast<DWORD>(sizeof(bit_count)), &received, 0u);
            return ((status == ERROR_SUCCESS) && (received == static_cast<DWORD>(sizeof(bit_count)))) && (bit_count == CERTIFICATE_KEY_BIT_COUNT);
        }

        bool does_private_key_match_certificate(PCCERT_CONTEXT candidate) const
        {
            array<uint8_t, VERIFICATION_DIGEST_SIZE> digest{};

            if(BCryptGenRandom(nullptr, digest.data(), static_cast<ULONG>(digest.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != CRYPTOGRAPHY_SUCCESS_STATUS)
            {
                fail(error_key_t::certificate_provision_failed);
            }

            DWORD signature_size = 0u;
            SECURITY_STATUS status = NCryptSignHash(key, nullptr, digest.data(), static_cast<DWORD>(digest.size()), nullptr, 0u, &signature_size, NCRYPT_SILENT_FLAG);

            if((status != ERROR_SUCCESS) || (signature_size == DWORD{0u}))
            {
                return false;
            }

            vector<uint8_t> signature(static_cast<size_t>(signature_size));
            status = NCryptSignHash(key, nullptr, digest.data(), static_cast<DWORD>(digest.size()), signature.data(), signature_size, &signature_size, NCRYPT_SILENT_FLAG);

            if(status != ERROR_SUCCESS)
            {
                return false;
            }

            BCRYPT_KEY_HANDLE public_key = nullptr;

            if(!CryptImportPublicKeyInfoEx2(X509_ASN_ENCODING, &candidate->pCertInfo->SubjectPublicKeyInfo, 0u, nullptr, &public_key))
            {
                return false;
            }

            NTSTATUS verification = BCryptVerifySignature(public_key, nullptr, digest.data(), static_cast<ULONG>(digest.size()), signature.data(), signature_size, 0u);
            BCryptDestroyKey(public_key);
            return verification == CRYPTOGRAPHY_SUCCESS_STATUS;
        }

        PCCERT_CONTEXT create_certificate()
        {
            if(key != INVALID_KEY_HANDLE)
            {
                NCryptFreeObject(key);
                key = INVALID_KEY_HANDLE;
            }

            SECURITY_STATUS status = NCryptCreatePersistedKey(provider, &key, NCRYPT_ECDSA_P256_ALGORITHM, CERTIFICATE_KEY_NAME, 0u, NCRYPT_OVERWRITE_KEY_FLAG);
            REQUIRE(status == ERROR_SUCCESS, error_key_t::certificate_provision_failed);
            status = NCryptFinalizeKey(key, NCRYPT_SILENT_FLAG);
            REQUIRE(status == ERROR_SUCCESS, error_key_t::certificate_provision_failed);
            DWORD subject_size = 0u;
            REQUIRE(CertStrToNameW(X509_ASN_ENCODING, CERTIFICATE_SUBJECT, CERT_X500_NAME_STR, nullptr, nullptr, &subject_size, nullptr) != FALSE, error_key_t::certificate_provision_failed);
            vector<uint8_t> subject_data(static_cast<size_t>(subject_size));

            if(!CertStrToNameW(X509_ASN_ENCODING, CERTIFICATE_SUBJECT, CERT_X500_NAME_STR, nullptr, subject_data.data(), &subject_size, nullptr))
            {
                fail(error_key_t::certificate_provision_failed);
            }

            CERT_NAME_BLOB subject{};
            subject.cbData = subject_size;
            subject.pbData = subject_data.data();
            CRYPT_KEY_PROV_INFO key_information{};
            key_information.pwszContainerName = const_cast<wchar_t *>(CERTIFICATE_KEY_NAME);
            key_information.pwszProvName = const_cast<wchar_t *>(MS_KEY_STORAGE_PROVIDER);
            key_information.dwKeySpec = CNG_LEGACY_KEY_SPEC;
            CRYPT_ALGORITHM_IDENTIFIER signature{};
            signature.pszObjId = const_cast<char *>(szOID_ECDSA_SHA256);
            SYSTEMTIME start{};
            GetSystemTime(&start);
            SYSTEMTIME end{};
            end.wYear = CERTIFICATE_EXPIRATION_YEAR;
            end.wMonth = CERTIFICATE_EXPIRATION_MONTH;
            end.wDay = CERTIFICATE_EXPIRATION_DAY;
            end.wHour = CERTIFICATE_EXPIRATION_HOUR;
            end.wMinute = CERTIFICATE_EXPIRATION_MINUTE;
            end.wSecond = CERTIFICATE_EXPIRATION_SECOND;
            PCCERT_CONTEXT created = CertCreateSelfSignCertificate(key, &subject, 0u, &key_information, &signature, &start, &end, nullptr);

            if(created == nullptr)
            {
                fail(error_key_t::certificate_provision_failed);
            }

            PCCERT_CONTEXT stored = nullptr;

            if(!CertAddCertificateContextToStore(store, created, CERT_STORE_ADD_REPLACE_EXISTING, &stored))
            {
                CertFreeCertificateContext(created);
                fail(error_key_t::certificate_provision_failed);
            }

            CertFreeCertificateContext(created);
            return stored;
        }

        bool does_certificate_match(PCCERT_CONTEXT candidate) const
        {
            DWORD size = 0u;
            bool has_key = CertGetCertificateContextProperty(candidate, CERT_KEY_PROV_INFO_PROP_ID, nullptr, &size) != FALSE;
            vector<uint8_t> key_data(static_cast<size_t>(size));

            if(has_key)
            {
                has_key = CertGetCertificateContextProperty(candidate, CERT_KEY_PROV_INFO_PROP_ID, key_data.data(), &size) != FALSE;
            }

            if(has_key && (key_data.size() < sizeof(CRYPT_KEY_PROV_INFO)))
            {
                return false;
            }

            if(has_key)
            {
                auto information = reinterpret_cast<const CRYPT_KEY_PROV_INFO *>(key_data.data());
                has_key = (((((information->pwszContainerName != nullptr) && (wstring(information->pwszContainerName) == CERTIFICATE_KEY_NAME)) && (information->pwszProvName != nullptr)) && (wstring(information->pwszProvName) == MS_KEY_STORAGE_PROVIDER)) && (information->dwKeySpec == CNG_LEGACY_KEY_SPEC)) && (information->dwFlags == DWORD{0u});

                if(((information->dwProvType != CNG_PROVIDER_TYPE) || (information->cProvParam != 0u)) || (information->rgProvParam != nullptr))
                {
                    return false;
                }
            }

            return (has_key && (CertVerifyTimeValidity(nullptr, candidate->pCertInfo) == 0)) && does_private_key_match_certificate(candidate);
        }

        void load_certificate()
        {
            SECURITY_STATUS status = NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0u);
            REQUIRE(status == ERROR_SUCCESS, error_key_t::certificate_provision_failed);
            status = NCryptOpenKey(provider, &key, CERTIFICATE_KEY_NAME, 0u, NCRYPT_SILENT_FLAG);

            if((status == ERROR_SUCCESS) && does_private_key_match_algorithm())
            {
                for(;;)
                {
                    certificate = CertFindCertificateInStore(store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0u, CERT_FIND_SUBJECT_STR_W, CERTIFICATE_SUBJECT_SEARCH, certificate);

                    if(certificate == nullptr)
                    {
                        break;
                    }

                    if(does_certificate_match(certificate))
                    {
                        return;
                    }
                }
            }

            certificate = create_certificate();
            REQUIRE(does_private_key_match_algorithm() && does_certificate_match(certificate), error_key_t::certificate_provision_failed);
        }

        static string calculate_public_key_fingerprint(PCCERT_CONTEXT certificate)
        {
            DWORD public_key_size = 0u;

            if(!CryptEncodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, &certificate->pCertInfo->SubjectPublicKeyInfo, 0u, nullptr, nullptr, &public_key_size))
            {
                fail(error_key_t::certificate_provision_failed);
            }

            vector<uint8_t> public_key(static_cast<size_t>(public_key_size));

            if(!CryptEncodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, &certificate->pCertInfo->SubjectPublicKeyInfo, 0u, nullptr, public_key.data(), &public_key_size))
            {
                fail(error_key_t::certificate_provision_failed);
            }

            DWORD hash_size = 0u;

            if(!CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0u, nullptr, public_key.data(), public_key_size, nullptr, &hash_size))
            {
                fail(error_key_t::certificate_provision_failed);
            }

            vector<uint8_t> hash(static_cast<size_t>(hash_size));

            if(!CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0u, nullptr, public_key.data(), public_key_size, hash.data(), &hash_size))
            {
                fail(error_key_t::certificate_provision_failed);
            }

            return convert_byte_buffer_to_hex(hash.data(), static_cast<size_t>(hash_size));
        }

        void initialize()
        {
            store = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0u, 0u, (CERT_SYSTEM_STORE_CURRENT_USER) | CERT_STORE_OPEN_EXISTING_FLAG, L"MY");

            if(store == nullptr)
            {
                fail(error_key_t::certificate_provision_failed);
            }

            load_certificate();
            public_key_fingerprint_value = calculate_public_key_fingerprint(certificate);
            tls_credential = make_shared<tls_server_credential>(certificate);
        }

        void release_resource_state() noexcept
        {
            tls_credential.reset();

            if(certificate != nullptr)
            {
                CertFreeCertificateContext(certificate);
                certificate = nullptr;
            }

            if(key != INVALID_KEY_HANDLE)
            {
                NCryptFreeObject(key);
                key = INVALID_KEY_HANDLE;
            }

            if(provider != INVALID_KEY_HANDLE)
            {
                NCryptFreeObject(provider);
                provider = INVALID_KEY_HANDLE;
            }

            if(store != nullptr)
            {
                CertCloseStore(store, 0u);
                store = nullptr;
            }
        }

    public:
        explicit implementation(const string &access_credential) : access_credential(access_credential)
        {
            try
            {
                initialize();
            }
            catch(...)
            {
                release_resource_state();
                throw;
            }
        }

        ~implementation()
        {
            release_resource_state();
        }

        shared_ptr<tls_server_credential> get_tls_credential() const
        {
            return tls_credential;
        }

        const string &get_access_credential() const
        {
            return access_credential;
        }

        const string &get_public_key_fingerprint() const
        {
            return public_key_fingerprint_value;
        }
};

shared_ptr<tls_server_credential> tls_server::get_tls_credential() const
{
    return state->get_tls_credential();
}

tls_server::tls_server(const string &access_credential) : state(make_unique<implementation>(access_credential))
{
}

tls_server::~tls_server() = default;

unique_ptr<tls_connection> tls_server::accept(shared_ptr<asio::ip::tcp::socket> socket) const
{
    return unique_ptr<tls_connection>(new tls_connection(move(socket), *this));
}

const string &tls_server::get_access_credential() const
{
    return state->get_access_credential();
}

const string &tls_server::get_public_key_fingerprint() const
{
    return state->get_public_key_fingerprint();
}