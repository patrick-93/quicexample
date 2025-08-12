#include <msquic.h>
#include <netinet/in.h>
#include <stdio.h>

#include "../common.h"
#include "server.h"

#define PORT 9977
#define IDLE_TIMEOUT 10000

QuicServer *new_quicserver() {
    QuicServer *q = calloc(1, sizeof(QuicServer));
    q->alpn = "sample";
    q->port = PORT;
    q->running = 1;

    return q;
}

// Run the server main loop
void quicserver_run(QuicServer *server) {
    if (!server) {
        return;
    }

    printf("Press Ctrl+C to stop the server\n");

    // Keep the server running
    while (server->running) {
        printf("\nqserver main loop\n");

        for (uint32_t i = 0; i < server->client_count; i++) {
            // check NULL pointer
            ClientConn *client = server->clients[i];
            if (!client) {
                printf("client conn is NULL at idx %u\n", i);
                continue;
            }

            // check if client has replied to initial message
            if (client->hostname == NULL) {
                printf("client conn at idx %u does not have hostname yet\n", i);
                continue;
            }

            QUIC_STATISTICS stats = {0};
            int result = get_conn_stats(server->MsQuic, client->conn, &stats);
            if (QUIC_FAILED(result)) {
                printf("get_conn_stats failed, returned %d\n", result);
            }

            QUIC_UINT62 id;
            result = get_stream_id(server->MsQuic, client->state_stream, &id);

            printf("client total stream bytes = %lu, client stream id = %lu, "
                   "client stream = [%p]\n",
                   stats.Send.TotalStreamBytes, id, client->state_stream);

            // check if client is waiting on a reply message
            if (client->state_waiting > 0) {
                printf("[%s]: waiting on reply, not polling\n",
                       client->hostname);
                continue;
            }

            if (!client->conn) {
                printf("[%s]: conn is NULL\n", client->hostname);
                continue;
            }
            if (!client->state_stream) {
                printf("[%s]: state stream is NULL\n", client->hostname);
                continue;
            }

            req_msg *msg = calloc(1, sizeof(req_msg));
            msg->type = REQ_MSG_DATA;
            msg->req_data_msg.dummy = 69;

            QUIC_BUFFER *req_buf = malloc(sizeof(QUIC_BUFFER));
            req_buf->Buffer = (uint8_t *)msg;
            req_buf->Length = sizeof(req_msg);

            // send the request msg
            QUIC_STATUS status = server->MsQuic->StreamSend(
                client->state_stream, req_buf, 1, QUIC_SEND_FLAG_NONE, req_buf);
            if (QUIC_FAILED(status)) {
                printf("qserver failed to send REQ_MSG_DATA over stream, "
                       "status = %u\n",
                       status);
                free(req_buf);
                free(msg);
                continue;
            }

            // set the waiting flag
            client->state_waiting = 1;

            printf("[%s]: sent request data message successfully\n",
                   client->hostname);
        }

        sleep(10);
    }

    printf("\nShutting down server...\n");
}

int quicserver_start(QuicServer *server) {
    QUIC_STATUS status = MsQuicOpen2(&server->MsQuic);
    if (status != 0) {
        printf("MsQuicOpen2 returned %d, failing\n", status);
        return status;
    }

    QUIC_REGISTRATION_CONFIG reg_config = {
        "quicserver", QUIC_EXECUTION_PROFILE_TYPE_MAX_THROUGHPUT};

    status =
        server->MsQuic->RegistrationOpen(&reg_config, &server->Registration);
    if (status != 0) {
        printf("MsQuic->RegistrationOpen returned %d, failing\n", status);
        return status;
    }

    // make the certificate struct
    QUIC_CERTIFICATE_FILE cert = {.CertificateFile = getenv("QUIC_CERT"),
                                  .PrivateKeyFile = getenv("QUIC_KEY")};

    // set up the tls config
    QUIC_CREDENTIAL_CONFIG cred_config = {0};
    cred_config.Type = QUIC_CREDENTIAL_TYPE_CERTIFICATE_FILE;
    cred_config.Flags = QUIC_CREDENTIAL_FLAG_NO_CERTIFICATE_VALIDATION;
    cred_config.CertificateFile = &cert;

    QUIC_BUFFER alpn = {(uint32_t)strlen(server->alpn),
                        (uint8_t *)server->alpn};

    QUIC_SETTINGS settings = {0};
    settings.IdleTimeoutMs = 60000;
    settings.IsSet.IdleTimeoutMs = TRUE;
    settings.ServerResumptionLevel = QUIC_SERVER_RESUME_ONLY;
    settings.IsSet.ServerResumptionLevel = TRUE;
    settings.PeerBidiStreamCount = 100;
    settings.IsSet.PeerBidiStreamCount = TRUE;

    status = server->MsQuic->ConfigurationOpen(server->Registration, &alpn, 1,
                                               &settings, sizeof(settings),
                                               NULL, &server->Configuration);
    if (status != 0) {
        printf("ConfigurationOpen failed: %d\n", status);
        return status;
    }

    status = server->MsQuic->ConfigurationLoadCredential(server->Configuration,
                                                         &cred_config);
    if (status != 0) {
        printf("ConfigurationLoadCredential failed: %d\n", status);
        return status;
    }

    status = server->MsQuic->ListenerOpen(server->Registration, listen_callback,
                                          server, &server->Listener);
    if (status != 0) {
        printf("ListenerOpen failed: %d\n", status);
        return status;
    }

    // Start listening for incoming connections
    QUIC_ADDR address = {0};
    QuicAddrSetFamily(&address, QUIC_ADDRESS_FAMILY_UNSPEC);
    QuicAddrSetPort(&address, server->port);

    status =
        server->MsQuic->ListenerStart(server->Listener, &alpn, 1, &address);
    if (QUIC_FAILED(status)) {
        printf("ListenerStart failed, 0x%x!\n", status);
        return status;
    }

    printf("QUIC server started on port %u with ALPN '%s'\n", server->port,
           server->alpn);

    return QUIC_STATUS_SUCCESS;
}

void quicserver_stop(QuicServer *server) {
    if (!server) {
        return;
    }

    server->running = 0;

    if (server->Listener) {
        server->MsQuic->ListenerStop(server->Listener);
    }
}

// Cleanup server resources
void quicserver_cleanup(QuicServer *server) {
    if (!server) {
        return;
    }

    if (server->Listener) {
        server->MsQuic->ListenerClose(server->Listener);
        server->Listener = NULL;
    }
    if (server->Configuration) {
        server->MsQuic->ConfigurationClose(server->Configuration);
        server->Configuration = NULL;
    }
    if (server->Registration) {
        server->MsQuic->RegistrationClose(server->Registration);
        server->Registration = NULL;
    }
    if (server->MsQuic) {
        MsQuicClose(server->MsQuic);
        server->MsQuic = NULL;
    }
}

// this is the server main function
int main(void) {
    QuicServer *server = new_quicserver();
    if (!server) {
        printf(
            "failed to initialize server pointer, new_qserver returned NULL\n");
        return -1;
    }

    QUIC_STATUS status = quicserver_start(server);
    if (status != 0) {
        printf("status after quicserver_start = %d\n", status);
        exit(status);
    }

    // Run the server
    quicserver_run(server);

    // Cleanup
    quicserver_stop(server);
    quicserver_cleanup(server);

    printf("made it to the end\n");
}
