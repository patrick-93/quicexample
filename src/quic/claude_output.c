#include <msquic.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Forward declarations
typedef struct QuicServer QuicServer;

// Server structure containing all state
typedef struct QuicServer {
    const QUIC_API_TABLE *MsQuic;
    HQUIC Registration;
    HQUIC Configuration;
    HQUIC Listener;
    volatile int running;
    const char *alpn;
    uint16_t port;
} QuicServer;

// Global server instance for signal handling
static QuicServer *g_server = NULL;

// Signal handler for graceful shutdown
void signal_handler(int sig) {
    if (g_server) {
        g_server->running = 0;
    }
}

// Forward declare callback functions
QUIC_STATUS QUIC_API ServerListenerCallback(HQUIC Listener, void *Context,
                                            QUIC_LISTENER_EVENT *Event);
QUIC_STATUS QUIC_API ServerConnectionCallback(HQUIC Connection, void *Context,
                                              QUIC_CONNECTION_EVENT *Event);
QUIC_STATUS QUIC_API ServerStreamCallback(HQUIC Stream, void *Context,
                                          QUIC_STREAM_EVENT *Event);

// Initialize the server structure
QUIC_STATUS QuicServer_Initialize(QuicServer *server, const char *alpn,
                                  uint16_t port) {
    if (!server || !alpn) {
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    memset(server, 0, sizeof(QuicServer));
    server->alpn = alpn;
    server->port = port;
    server->running = 1;

    return QUIC_STATUS_SUCCESS;
}

// Start the QUIC server
QUIC_STATUS QuicServer_Start(QuicServer *server) {
    QUIC_STATUS Status;

    if (!server) {
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    // Initialize MsQuic
    Status = MsQuicOpen2(&server->MsQuic);
    if (QUIC_FAILED(Status)) {
        printf("MsQuicOpen2 failed, 0x%x!\n", Status);
        return Status;
    }

    // Create a registration for the app's connections
    const QUIC_REGISTRATION_CONFIG RegConfig = {
        "quicserver", QUIC_EXECUTION_PROFILE_LOW_LATENCY};
    Status =
        server->MsQuic->RegistrationOpen(&RegConfig, &server->Registration);
    if (QUIC_FAILED(Status)) {
        printf("RegistrationOpen failed, 0x%x!\n", Status);
        return Status;
    }

    // Configure the server's security config using certificate from header
    QUIC_CREDENTIAL_CONFIG CredConfig;
    memset(&CredConfig, 0, sizeof(CredConfig));

    // Option 1: If you have PKCS#12 data (certificate + private key bundled)
    CredConfig.Type = QUIC_CREDENTIAL_TYPE_CERTIFICATE_PKCS12;

    QUIC_CERTIFICATE_PKCS12 CertPkcs12;
    CertPkcs12.Asn1Blob = cert_data;           // From your cert.h header
    CertPkcs12.Asn1BlobLength = cert_data_len; // From your cert.h header
    CertPkcs12.PrivateKeyPassword = NULL; // Set if your PKCS12 has a password

    CredConfig.CertificatePkcs12 = &CertPkcs12;
    CredConfig.Flags = QUIC_CREDENTIAL_FLAG_NONE;

    // Option 2: If you have a certificate context (Windows)
    // CredConfig.Type = QUIC_CREDENTIAL_TYPE_CERTIFICATE_CONTEXT;
    // CredConfig.CertificateContext = your_cert_context;

    // Option 3: Use certificate files instead of embedded data
    // CredConfig.Type = QUIC_CREDENTIAL_TYPE_CERTIFICATE_FILE;
    // QUIC_CERTIFICATE_FILE CertFile = { "path/to/cert.pem", "path/to/key.pem"
    // }; CredConfig.CertificateFile = &CertFile;

    // Allocate/initialize the configuration object, with the configured ALPN
    // and settings
    QUIC_BUFFER Alpn = {(uint32_t)strlen(server->alpn),
                        (uint8_t *)server->alpn};
    QUIC_SETTINGS Settings = {0};
    Settings.IdleTimeoutMs = 60000;
    Settings.IsSet.IdleTimeoutMs = TRUE;
    Settings.ServerResumptionLevel = QUIC_SERVER_RESUME_AND_ZERORTT;
    Settings.IsSet.ServerResumptionLevel = TRUE;
    Settings.PeerBidiStreamCount = 1;
    Settings.IsSet.PeerBidiStreamCount = TRUE;

    Status = server->MsQuic->ConfigurationOpen(server->Registration, &Alpn, 1,
                                               &Settings, sizeof(Settings),
                                               NULL, &server->Configuration);
    if (QUIC_FAILED(Status)) {
        printf("ConfigurationOpen failed, 0x%x!\n", Status);
        return Status;
    }

    // Load the server's certificate & private key
    Status = server->MsQuic->ConfigurationLoadCredential(server->Configuration,
                                                         &CredConfig);
    if (QUIC_FAILED(Status)) {
        printf("ConfigurationLoadCredential failed, 0x%x!\n", Status);
        return Status;
    }

    // Create/allocate a new listener object
    Status = server->MsQuic->ListenerOpen(server->Registration,
                                          ServerListenerCallback, server,
                                          &server->Listener);
    if (QUIC_FAILED(Status)) {
        printf("ListenerOpen failed, 0x%x!\n", Status);
        return Status;
    }

    // Start listening for incoming connections
    QUIC_ADDR Address = {0};
    QuicAddrSetFamily(&Address, QUIC_ADDRESS_FAMILY_UNSPEC);
    QuicAddrSetPort(&Address, server->port);

    Status =
        server->MsQuic->ListenerStart(server->Listener, &Alpn, 1, &Address);
    if (QUIC_FAILED(Status)) {
        printf("ListenerStart failed, 0x%x!\n", Status);
        return Status;
    }

    printf("QUIC server started on port %u with ALPN '%s'\n", server->port,
           server->alpn);
    return QUIC_STATUS_SUCCESS;
}

// Stop the server
void QuicServer_Stop(QuicServer *server) {
    if (!server) {
        return;
    }

    server->running = 0;

    if (server->Listener) {
        server->MsQuic->ListenerStop(server->Listener);
    }
}

// Cleanup server resources
void QuicServer_Cleanup(QuicServer *server) {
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

// Run the server main loop
void QuicServer_Run(QuicServer *server) {
    if (!server) {
        return;
    }

    printf("Press Ctrl+C to stop the server\n");

    // Keep the server running
    while (server->running) {
        Sleep(100); // Sleep for 100ms (Windows) - use usleep(100000) on Linux
    }

    printf("\nShutting down server...\n");
}

// Callback for server events
_IRQL_requires_max_(PASSIVE_LEVEL)
    _Function_class_(QUIC_LISTENER_CALLBACK) QUIC_STATUS QUIC_API
    ServerListenerCallback(_In_ HQUIC Listener, _In_opt_ void *Context,
                           _Inout_ QUIC_LISTENER_EVENT *Event) {
    QuicServer *server = (QuicServer *)Context;
    QUIC_STATUS Status = QUIC_STATUS_NOT_SUPPORTED;

    if (!server) {
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (Event->Type) {
    case QUIC_LISTENER_EVENT_NEW_CONNECTION:
        printf("New connection received from %s\n",
               Event->NEW_CONNECTION.Info->RemoteAddress ? "client"
                                                         : "unknown");
        // Simply return success to accept the connection
        // The connection will use ServerConnectionCallback which was set when
        // creating the listener
        Status = QUIC_STATUS_SUCCESS;
        break;
    default:
        break;
    }

    return Status;
}

// Connection callback
_IRQL_requires_max_(PASSIVE_LEVEL)
    _Function_class_(QUIC_CONNECTION_CALLBACK) QUIC_STATUS QUIC_API
    ServerConnectionCallback(_In_ HQUIC Connection, _In_opt_ void *Context,
                             _Inout_ QUIC_CONNECTION_EVENT *Event) {
    QuicServer *server = (QuicServer *)Context;

    if (!server) {
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (Event->Type) {
    case QUIC_CONNECTION_EVENT_CONNECTED:
        printf("Client connected successfully\n");
        server->MsQuic->ConnectionSendResumptionTicket(
            Connection, QUIC_SEND_RESUMPTION_FLAG_NONE, 0, NULL);
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT:
        if (Event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status ==
            QUIC_STATUS_CONNECTION_IDLE) {
            printf("Connection idle timeout\n");
        } else {
            printf("Connection shutdown by transport, 0x%x\n",
                   Event->SHUTDOWN_INITIATED_BY_TRANSPORT.Status);
        }
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_PEER:
        printf("Connection shutdown by peer, 0x%llu\n",
               (unsigned long long)Event->SHUTDOWN_INITIATED_BY_PEER.ErrorCode);
        break;

    case QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE:
        printf("Connection shutdown complete\n");
        server->MsQuic->ConnectionClose(Connection);
        break;

    case QUIC_CONNECTION_EVENT_PEER_STREAM_STARTED:
        printf("Peer started new stream\n");
        // Set the stream callback handler using the correct API
        server->MsQuic->SetCallbackHandler(Event->PEER_STREAM_STARTED.Stream,
                                           (void *)ServerStreamCallback,
                                           server);
        break;

    case QUIC_CONNECTION_EVENT_RESUMED:
        printf("Connection resumed\n");
        break;

    default:
        break;
    }

    return QUIC_STATUS_SUCCESS;
}

// Stream callback
_IRQL_requires_max_(PASSIVE_LEVEL)
    _Function_class_(QUIC_STREAM_CALLBACK) QUIC_STATUS QUIC_API
    ServerStreamCallback(_In_ HQUIC Stream, _In_opt_ void *Context,
                         _Inout_ QUIC_STREAM_EVENT *Event) {
    QuicServer *server = (QuicServer *)Context;

    if (!server) {
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (Event->Type) {
    case QUIC_STREAM_EVENT_START_COMPLETE:
        printf("Stream start complete\n");
        break;

    case QUIC_STREAM_EVENT_RECEIVE:
        printf("Received %u bytes on stream\n",
               Event->RECEIVE.TotalBufferLength);

        // Echo the received data back to client
        for (uint32_t i = 0; i < Event->RECEIVE.BufferCount; ++i) {
            QUIC_BUFFER *Buffer = &Event->RECEIVE.Buffers[i];
            printf("Data: %.*s\n", (int)Buffer->Length, (char *)Buffer->Buffer);

            // Send echo response
            QUIC_BUFFER SendBuffer = {Buffer->Length, Buffer->Buffer};
            server->MsQuic->StreamSend(Stream, &SendBuffer, 1,
                                       QUIC_SEND_FLAG_NONE, NULL);
        }
        break;

    case QUIC_STREAM_EVENT_SEND_COMPLETE:
        printf("Stream send complete\n");
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_SHUTDOWN:
        printf("Peer shut down stream send\n");
        break;

    case QUIC_STREAM_EVENT_PEER_SEND_ABORTED:
        printf("Peer aborted stream send\n");
        break;

    case QUIC_STREAM_EVENT_SHUTDOWN_COMPLETE:
        printf("Stream shutdown complete\n");
        server->MsQuic->StreamClose(Stream);
        break;

    default:
        break;
    }

    return QUIC_STATUS_SUCCESS;
}

int main(int argc, char *argv[]) {
    QUIC_STATUS Status;
    QuicServer server;

    // Parse command line arguments (optional)
    const char *alpn = "sample";
    uint16_t port = 4433;

    if (argc >= 2) {
        port = (uint16_t)atoi(argv[1]);
    }
    if (argc >= 3) {
        alpn = argv[2];
    }

    // Initialize server
    Status = QuicServer_Initialize(&server, alpn, port);
    if (QUIC_FAILED(Status)) {
        printf("Failed to initialize server, 0x%x!\n", Status);
        return 1;
    }

    // Set up global reference for signal handler
    g_server = &server;
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Start the server
    Status = QuicServer_Start(&server);
    if (QUIC_FAILED(Status)) {
        printf("Failed to start server, 0x%x!\n", Status);
        QuicServer_Cleanup(&server);
        return 1;
    }

    // Run the server
    QuicServer_Run(&server);

    // Cleanup
    QuicServer_Stop(&server);
    QuicServer_Cleanup(&server);

    return 0;
}
