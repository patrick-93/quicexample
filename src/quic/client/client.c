#include "client.h"
#include "../common.h"

#include <stdio.h>

#define PORT 9977
#define IDLE_TIMEOUT 10000

uint32_t SendBufferLength = 100;

// this is the client main function
int main(void) {
    // create client
    QuicClient client = {0};
    client.port = PORT;
    client.opts.hostname = "client01.example.com";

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
    if (QUIC_FAILED(status)) {
        printf("MsQuic->ConnectionStart failed, status = %d\n", status);
        return status;
    }

    printf("qclient started\n");
    while (1) {
        if (client.conn) {
            QUIC_STATISTICS stats = {0};
            int result = get_conn_stats(client.MsQuic, client.conn, &stats);
            if (QUIC_FAILED(result)) {
                printf("get_conn_stats failed, returned %d\n", result);
            }
            printf("client total stream bytes = %lu\n",
                   stats.Recv.TotalStreamBytes);
        }

        printf("\nqclient main loop\n");

        if (client.conn == NULL) {
            printf("client.conn is NULL\n");
        } else {
            printf("client.conn is not NULL\n");
        }

        if (client.stream == NULL) {
            printf("client.stream is NULL\n");
        } else {
            QUIC_UINT62 id = 0;
            int result = get_stream_id(client.MsQuic, client.stream, &id);

            printf("client.stream is not NULL, id = %lu\n", id);
        }
        sleep(3);
    }
}
