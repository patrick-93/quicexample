#ifndef QCLIENT_H
#define QCLIENT_H

#include <msquic.h>

typedef struct QuicClient {
    const QUIC_API_TABLE *MsQuic;
    HQUIC Registration;
    HQUIC Configuration;
    HQUIC conn;
    const char *alpn;
    uint16_t port;

} QuicClient;

extern uint32_t SendBufferLength; // = 100;

void ClientSend(QuicClient *client, HQUIC Connection);

QUIC_STATUS client_conn_callback(HQUIC conn, void *ctx,
                                 QUIC_CONNECTION_EVENT *event);

QUIC_STATUS client_stream_callback(HQUIC stream, void *ctx,
                                   QUIC_STREAM_EVENT *event);

#endif
