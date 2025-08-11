#ifndef QSERVER_H
#define QSERVER_H

#include <msquic.h>
#include <pthread.h>

#ifndef MAXCLIENTS
#define MAXCLIENTS 10
#endif

#ifndef CLIENT_HOSTNAME_LEN
#define CLIENT_HOSTNAME_LEN 64
#endif

enum QSERVER_STREAM_TYPE {
    QSERVER_STREAM_TYPE_UNKNOWN,
    QSERVER_STREAM_TYPE_STATE,
    QSERVER_STREAM_TYPE_CMD
};
typedef uint32_t QSERVER_STREAM_TYPE;

typedef struct ClientConn {
    char *hostname;
    HQUIC conn;
    HQUIC state_stream;
    int state_waiting;
    pthread_mutex_t mu;
    uint32_t server_idx;
} ClientConn;

typedef struct QuicServer {
    const QUIC_API_TABLE *MsQuic;
    HQUIC Registration;
    HQUIC Configuration;
    HQUIC Listener;

    ClientConn *clients[MAXCLIENTS];
    uint32_t client_count;

    volatile int running;
    const char *alpn;
    uint16_t port;
    pthread_mutex_t mu;
} QuicServer;

typedef struct {
    QSERVER_STREAM_TYPE type;
    QuicServer *server;
    ClientConn *client;
} server_stream_ctx;

QUIC_STATUS QUIC_API stream_callback(HQUIC Stream, void *ctx,
                                     QUIC_STREAM_EVENT *event);

QUIC_STATUS QUIC_API conn_callback(HQUIC conn, void *ctx,
                                   QUIC_CONNECTION_EVENT *event);

QUIC_STATUS listen_callback(HQUIC listener, void *ctx,
                            QUIC_LISTENER_EVENT *event);

#endif
