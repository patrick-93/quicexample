#ifndef QSERVER_H
#define QSERVER_H

#include <msquic.h>

typedef struct ClientConn {
    char hostname[64];
    HQUIC conn;
    HQUIC stream;
} ClientConn;

typedef struct QuicServer {
    const QUIC_API_TABLE *MsQuic;
    HQUIC Registration;
    HQUIC Configuration;
    HQUIC Listener;

    volatile int running;
    const char *alpn;
    uint16_t port;
} QuicServer;

QUIC_STATUS QUIC_API stream_callback(HQUIC Stream, void *ctx,
                                     QUIC_STREAM_EVENT *event);

QUIC_STATUS QUIC_API conn_callback(HQUIC conn, void *ctx,
                                   QUIC_CONNECTION_EVENT *event);

QUIC_STATUS listen_callback(HQUIC listener, void *ctx,
                            QUIC_LISTENER_EVENT *event);

#endif
