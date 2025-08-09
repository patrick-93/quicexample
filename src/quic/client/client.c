#include "client.h"
#include <stdio.h>

#define PORT 9977
#define IDLE_TIMEOUT 10000

uint32_t SendBufferLength = 100;

/*
1. make the QUIC_SETTINGS struct - quic protocol settings

2. make the QUIC_CREDENTIAL_CONFIG struct - certs stuff

3. use MsQuic->ConfigurationOpen
    - sets the HQUIC registration struct

4. use MsQuic->ConfigurationLoadCredential
    - adds the cert into the HQUIC configuration struct

5. Create an HQUIC Connection struct and use MsQuic->ConnectionOpen
   to set the Client connection callback function

6. example shows setting a 'Resumption' parameter on the client connection,
   not sure if this is needed yet or not?

7. use MsQuic->ConnectionStart to start the connection to a host:port

8. Callback function takes over from here
*/

int main(void) {
    // create client
    QuicClient client = {0};
    client.port = PORT;

    // open the api handle
    QUIC_STATUS status = MsQuicOpen2(&client.MsQuic);
    if (status != QUIC_STATUS_SUCCESS) {
        printf("client: MsQuicOpen2 returned %d\n", status);
        return status;
    }

    const QUIC_REGISTRATION_CONFIG reg_config = {
        "quicsample", QUIC_EXECUTION_PROFILE_LOW_LATENCY};
    status = client.MsQuic->RegistrationOpen(&reg_config, &client.Registration);
    if (status != QUIC_STATUS_SUCCESS) {
        printf("MsQuic->RegistrationOpen failed, returned %d\n", status);
        return status;
    }

    // fake ALPN, idk what the point of this is yet
    const QUIC_BUFFER alpn = {sizeof("sample") - 1, (uint8_t *)"sample"};

    // make the settings struct
    QUIC_SETTINGS settings = {0};
    settings.IdleTimeoutMs = 60000;
    settings.IsSet.IdleTimeoutMs = TRUE;
    settings.ServerResumptionLevel = QUIC_SERVER_RESUME_ONLY;
    settings.IsSet.ServerResumptionLevel = TRUE;
    settings.PeerBidiStreamCount = 100;
    settings.IsSet.PeerBidiStreamCount = TRUE;

    status = client.MsQuic->ConfigurationOpen(client.Registration, &alpn, 1,
                                              &settings, sizeof(settings), NULL,
                                              &client.Configuration);
    if (status != QUIC_STATUS_SUCCESS) {
        printf("MsQuic->ConfigurationOpen failed, status = %d\n", status);
        return status;
    }

    // make the certificate struct
    QUIC_CERTIFICATE_FILE cert = {.CertificateFile = getenv("QUIC_CERT"),
                                  .PrivateKeyFile = getenv("QUIC_KEY")};

    // set up the tls config
    QUIC_CREDENTIAL_CONFIG cred_config = {0};
    cred_config.Type = QUIC_CREDENTIAL_TYPE_CERTIFICATE_FILE;
    cred_config.Flags = QUIC_CREDENTIAL_FLAG_NO_CERTIFICATE_VALIDATION |
                        QUIC_CREDENTIAL_FLAG_CLIENT;
    cred_config.CertificateFile = &cert;

    status = client.MsQuic->ConfigurationLoadCredential(client.Configuration,
                                                        &cred_config);
    if (status != QUIC_STATUS_SUCCESS) {
        printf("MsQuic->ConfigurationLoadCredential failed, status = %d\n",
               status);
        return status;
    }

    status = client.MsQuic->ConnectionOpen(
        client.Registration, client_conn_callback, &client, &client.conn);
    if (status != QUIC_STATUS_SUCCESS) {
        printf("MsQuic->ConnectionOpen failed, status = %d\n", status);
        return status;
    }

    const char *server = "127.0.0.1";
    status = client.MsQuic->ConnectionStart(client.conn, client.Configuration,
                                            QUIC_ADDRESS_FAMILY_UNSPEC, server,
                                            PORT);
    if (status != QUIC_STATUS_SUCCESS) {
        printf("MsQuic->ConnectionStart failed, status = %d\n", status);
        // return status;
    }

    printf("qclient started\n");
    while (1) {
        printf("while loop\n");
        sleep(3);
    }
}
