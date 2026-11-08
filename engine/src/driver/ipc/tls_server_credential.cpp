#include "tls_server_credential.h"
#include "ipc_security.h"
#include <Windows.h>
#include <winternl.h>
#include <schannel.h>
#include <security.h>
#include <wincrypt.h>
#include <cstdint>
#include <memory>

using namespace std;

class tls_server_credential::implementation
{
    private:
        CredHandle handle{};

    public:
        explicit implementation(const void *certificate)
        {
            PCCERT_CONTEXT certificate_list[] = {static_cast<PCCERT_CONTEXT>(certificate)};
            TLS_PARAMETERS parameter{};
            parameter.grbitDisabledProtocols = (((SP_PROT_SSL2) | (SP_PROT_SSL3)) | (SP_PROT_TLS1_0)) | (SP_PROT_TLS1_1);
            SCH_CREDENTIALS credential_configuration{};
            credential_configuration.dwVersion = SCH_CREDENTIALS_VERSION;
            credential_configuration.cCreds = 1u;
            credential_configuration.paCred = certificate_list;
            credential_configuration.dwFlags = SCH_USE_STRONG_CRYPTO;
            credential_configuration.cTlsParameters = 1u;
            credential_configuration.pTlsParameters = &parameter;
            TimeStamp expiry{};
            SECURITY_STATUS status = AcquireCredentialsHandleW(nullptr, const_cast<wchar_t *>(UNISP_NAME_W), SECPKG_CRED_INBOUND, nullptr, &credential_configuration, nullptr, nullptr, &handle, &expiry);
            REQUIRE_SECURITY_STATUS(static_cast<int32_t>(status));
        }

        ~implementation()
        {
            FreeCredentialsHandle(&handle);
        }

        void *get_native_handle()
        {
            return &handle;
        }
};

tls_server_credential::tls_server_credential(const void *certificate) : state(make_unique<implementation>(certificate))
{
}

tls_server_credential::~tls_server_credential() = default;

void *tls_server_credential::get_native_handle() const
{
    return state->get_native_handle();
}