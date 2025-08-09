#include <msquic.h>
#include <stdio.h>

#define PORT 9977
#define IDLE_TIMEOUT 10000

typedef struct QuicServer {
    const QUIC_API_TABLE *MsQuic;
    HQUIC Registration;
    HQUIC Configuration;
    HQUIC Listener;
    volatile int running;
    const char *alpn;
    uint16_t port;
} QuicServer;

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
        printf("server is still running\n");
        sleep(10);
    }

    printf("\nShutting down server...\n");
}

// stream callback function, not sure where this is supposed to go yet
QUIC_STATUS QUIC_API stream_callback(HQUIC Stream, void *ctx,
                                     QUIC_STREAM_EVENT *event) {

    printf("stream_callback: fired\n");
    QUIC_STATUS status = QUIC_STATUS_SUCCESS;
    QuicServer *server = (QuicServer *)ctx;

    if (!server) {
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (event->Type) {
    case QUIC_STREAM_EVENT_START_COMPLETE:
        printf("stream_callback: Stream start complete\n");
        break;

    case QUIC_STREAM_EVENT_RECEIVE:
        printf("stream_callback: Received %lu bytes on stream\n",
               event->RECEIVE.TotalBufferLength);

        // Echo the received data back to client
        for (uint32_t i = 0; i < event->RECEIVE.BufferCount; ++i) {
            const QUIC_BUFFER *Buffer = &event->RECEIVE.Buffers[i];
            printf("Data: %.*s\n", (int)Buffer->Length, (char *)Buffer->Buffer);

            // Send echo response
            // QUIC_BUFFER SendBuffer = {Buffer->Length, Buffer->Buffer};

            uint8_t *copied_data = malloc(Buffer->Length);
            if (!copied_data) {
                printf("stream_callback: failed to allocate memory for send "
                       "buffer\n");
                return QUIC_STATUS_OUT_OF_MEMORY;
            }
            memcpy(copied_data, Buffer->Buffer, Buffer->Length);
            QUIC_BUFFER *SendBuffer = malloc(sizeof(QUIC_BUFFER));
            SendBuffer->Length = Buffer->Length;
            SendBuffer->Buffer = copied_data;

            /*
QUIC_BUFFER SendBuffer = {.Length = Buffer->Length,
                  .Buffer = copied_data};
            */
            status = server->MsQuic->StreamSend(
                Stream, SendBuffer, 1, QUIC_SEND_FLAG_NONE, SendBuffer);
            if (QUIC_FAILED(status)) {
                printf("stream_callback: StreamSend failed: 0x%x\n", status);
                free(copied_data);
                return status;
            }
        }
        break;

    case QUIC_STREAM_EVENT_SEND_COMPLETE:
        printf("stream_callback: Stream send complete\n");

        // free the malloc'ed buffer created in event QUIC_STREAM_EVENT_RECEIVE
        // if it's not null
        if (event->SEND_COMPLETE.ClientContext) {
            // free(event->SEND_COMPLETE.ClientContext);
            QUIC_BUFFER *buf =
                (QUIC_BUFFER *)event->SEND_COMPLETE.ClientContext;
            printf("stream_callback: attempting to free buffer: length = %u, "
                   "Buffer = %p\n",
                   buf->Length, buf->Buffer);
            if (buf->Buffer) {
                free(buf->Buffer);
            }

            free(buf);
        }
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_SHUTDOWN:
        printf("stream_callback: Peer shut down stream send\n");
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_ABORTED:
        printf("stream_callback: Peer aborted stream send\n");
        break;

    case QUIC_STREAM_EVENT_SHUTDOWN_COMPLETE:
        printf("stream_callback: Stream shutdown complete\n");
        server->MsQuic->StreamClose(Stream);
        break;

    default:
        printf("stream_callback: hit default event case\n");
        break;
    }

    return QUIC_STATUS_SUCCESS;
}

// connection callback function
QUIC_STATUS QUIC_API conn_callback(HQUIC conn, void *ctx,
                                   QUIC_CONNECTION_EVENT *event) {
    printf("conn_callback: fired\n");
    QuicServer *server = (QuicServer *)ctx;

    if (!server) {
        printf("conn_callback: failed to cast ctx into QuicServer*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (event->Type) {
    case QUIC_CONNECTION_EVENT_CONNECTED:
        printf("conn_callback: Client connected successfully\n");
        server->MsQuic->ConnectionSendResumptionTicket(
            conn, QUIC_SEND_RESUMPTION_FLAG_NONE, 0, NULL);
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT:
        if (event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status ==
            QUIC_STATUS_CONNECTION_IDLE) {
            printf("conn_callback: Connection idle timeout\n");
        } else {
            printf("conn_callback: Connection shutdown by transport, 0x%x\n",
                   event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status);
        }
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_PEER:
        printf("conn_callback: Connection shutdown by peer, 0x%llu\n",
               (unsigned long long)event->SHUTDOWN_INITIATED_BY_PEER.ErrorCode);
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE:
        printf("conn_callback: Connection shutdown complete\n");
        server->MsQuic->ConnectionClose(conn);
        break;

    case QUIC_CONNECTION_EVENT_PEER_STREAM_STARTED:
        printf("conn_callback: Peer started new stream\n");
        server->MsQuic->SetCallbackHandler(event->PEER_STREAM_STARTED.Stream,
                                           stream_callback, server);

        break;

    case QUIC_CONNECTION_EVENT_RESUMED:
        printf("Connection resumed\n");
        break;

    default:
        printf("conn_callback: unhandled event type = %d\n", event->Type);
        break;
    }

    return QUIC_STATUS_SUCCESS;
}

// listener callback function, used in quicserver_start
QUIC_STATUS listen_callback(HQUIC listener, void *ctx,
                            QUIC_LISTENER_EVENT *event) {
    printf("listener callback fired\n");
    QuicServer *server = (QuicServer *)ctx;
    if (!server) {
        printf("listen_callback: failed to cast ctx to QuicServer*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    // set status to bad, returning a QUIC_STATUS_SUCCESS tells MsQuic
    // something about connection is accepted I think?
    QUIC_STATUS status = QUIC_STATUS_NOT_SUPPORTED;

    // handle the available event types
    switch (event->Type) {

    // new connection event
    case QUIC_LISTENER_EVENT_NEW_CONNECTION:
        printf("listen_callback: new connection\n");

        // set the callback handler for the connection
        server->MsQuic->SetCallbackHandler(event->NEW_CONNECTION.Connection,
                                           conn_callback, server);

        status = server->MsQuic->ConnectionSetConfiguration(
            event->NEW_CONNECTION.Connection, server->Configuration);
        if (status != 0) {
            return status;
        }

        status = QUIC_STATUS_SUCCESS;
        break;
    case QUIC_LISTENER_EVENT_STOP_COMPLETE:
        printf("listen_callback: event = stop_complete\n");
    default:
        printf("listen_callback: unhandled event type: %d\n", event->Type);
    }

    return status;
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
