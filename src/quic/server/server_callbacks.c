#include "../common.h"
#include "server.h"

QUIC_STATUS QUIC_API stream_callback(HQUIC Stream, void *ctx,
                                     QUIC_STREAM_EVENT *event) {

    printf("stream_callback: fired\n");
    QUIC_STATUS status = QUIC_STATUS_SUCCESS;
    QuicServer *server = (QuicServer *)ctx;

    if (!server) {
        printf("stream_callback: failed to cast ctx to QuicServer*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    switch (event->Type) {
    case QUIC_STREAM_EVENT_START_COMPLETE:
        printf("stream_callback: Stream start complete\n");
        break;

    case QUIC_STREAM_EVENT_RECEIVE:
        printf("stream_callback: Received %lu bytes on stream, buffer count = "
               "%u\n",
               event->RECEIVE.TotalBufferLength, event->RECEIVE.BufferCount);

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

    QUIC_STATUS status = QUIC_STATUS_SUCCESS;

    if (!server) {
        printf("conn_callback: failed to cast ctx into QuicServer*\n");
        return QUIC_STATUS_INVALID_PARAMETER;
    }

    QUIC_ADDR remote = {0};

    switch (event->Type) {
    case QUIC_CONNECTION_EVENT_CONNECTED:
        status = server->MsQuic->ConnectionSendResumptionTicket(
            conn, QUIC_SEND_RESUMPTION_FLAG_NONE, 0, NULL);
        if (QUIC_FAILED(status)) {
            printf("conn_callback: ConnectionSendResumptionTicket failed, "
                   "returned %d\n",
                   status);
            return status;
        }

        char remote[INET6_ADDRSTRLEN] = {0};
        int result = get_connection_address(server->MsQuic, conn, remote,
                                            INET6_ADDRSTRLEN);
        if (result != 0) {
            printf("conn_callback: failed to get conn address, result = %d\n",
                   result);
        }

        printf("conn_callback: Client [%s] connected successfully\n", remote);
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
